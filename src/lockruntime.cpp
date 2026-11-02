// SPDX-License-Identifier: GPL-3.0-or-later
#include "lockruntime.h"

#include "actionguard.h"
#include "browsingguard.h"
#include "lockcoordinator.h"
#include "locksettings.h"
#include "locksettingsdialog.h"
#include "playlistguard.h"
#include "playbackguard.h"
#include "seekguard.h"

#include <core/player/playercontroller.h>
#include <core/playlist/playlisthandler.h>
#include <core/plugins/coreplugincontext.h>
#include <gui/playlist/currentplaylistcontroller.h>
#include <gui/fywidget.h>
#include <gui/plugins/guiplugincontext.h>
#include <gui/trackselectioncontroller.h>
#include <gui/guiconstants.h>
#include <utils/actions/actioncontainer.h>
#include <utils/actions/actionmanager.h>
#include <utils/actions/command.h>
#include <utils/fypaths.h>
#include <utils/settings/settingsmanager.h>

#include <QAction>
#include <QDir>
#include <QLoggingCategory>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTimer>

namespace Fooyin::SessionLock {
namespace {
bool blocksActivation(QWidget* widget, QEvent* event, LockScope scope)
{
    if(scope.playback && scope.playlists) return true;
    for(auto* parent = widget; parent; parent = parent->parentWidget()) {
        auto* root = qobject_cast<FyWidget*>(parent);
        if(!root) continue;
        QJsonObject config;
        root->saveLayoutData(config);
        const bool keyboard = WidgetInputFilter::isKeyInput(event);
        const bool middle = !keyboard && static_cast<QMouseEvent*>(event)->button() == Qt::MiddleButton;
        // Playlist Enter always plays; library/filter Enter uses the double-click action.
        const bool playlist = root->inherits("Fooyin::PlaylistWidget");
        const auto action = playlist && keyboard ? TrackAction::Play
            : static_cast<TrackAction>(config.value(middle ? QStringLiteral("MiddleClickAction")
                                                         : QStringLiteral("DoubleClickAction")).toInt(
                                                             playlist && !middle ? static_cast<int>(TrackAction::Play) : 0));
        if(action == TrackAction::None) return false;
        if(action == TrackAction::Play) return scope.playback;
        // Some content actions also start playback. They cannot run while either
        // affected domain is protected; pure content actions remain available.
        return scope.playlists || (scope.playback
            && (config.value(playlist ? QStringLiteral("StartPlaybackOnSend") : QStringLiteral("SendPlayback")).toBool()
                || static_cast<int>(action) == 9)); // AddCurrentPlaylistAndPlayIfStopped on newer hosts.
    }
    return scope.playback || scope.playlists;
}
}

LockRuntime::LockRuntime(QString recoveryPath, QString settingsPath)
    : m_coordinator{std::make_unique<LockCoordinator>(
          recoveryPath.isEmpty() ? QDir{Utils::statePath()}.filePath(QStringLiteral("session-lock-recovery.json"))
                                 : recoveryPath)}
    , m_settingsPath{std::move(settingsPath)}
{
    setObjectName(QStringLiteral("SessionLock.Runtime"));
    connect(m_coordinator.get(), &LockCoordinator::stateChanged, this, &LockRuntime::updateAction);
    connect(m_coordinator.get(), &LockCoordinator::failure, this, [this](const QString& error) {
        qWarning().noquote() << "Session Lock:" << error;
        updateAction();
    });
}

LockRuntime::~LockRuntime()
{
    delete m_dialog.data();
    m_coordinator->shutdown(); // Restore while borrowed services and the control still exist.
    if(m_services.actions && m_toggle) {
        m_services.actions->unregisterAction(m_toggle, ToggleActionId);
    }
    delete m_toggle;
}

bool LockRuntime::initialiseCore(const CorePluginContext& context)
{
    if(m_coreInitialised) {
        return false;
    }
    m_services.player    = context.playerController;
    m_services.playlists = context.playlistHandler;
    m_services.settings  = context.settingsManager;
    m_services.database  = context.dbPool;
    m_settings = std::make_unique<LockSettings>(context.settingsManager);
    connect(m_settings.get(), &LockSettings::scopeChanged, this, [this]() {
        if(m_coordinator->state() == LockCoordinator::State::Locked && m_coordinator->setLocked(false)) {
            m_coordinator->setLocked(true, m_settings->scope());
        }
        updateAction();
    });
    if(m_services.playlists) {
        connect(m_services.playlists, &PlaylistHandler::playlistsPopulated, this, [this]() {
            m_playlistsReady = true;
            recoverWhenReady();
        });
    }
    m_coreInitialised    = true;
    return true;
}

bool LockRuntime::initialiseGui(const GuiPluginContext& context)
{
    if(!m_coreInitialised || m_guiInitialised) {
        return false;
    }
    m_services.actions         = context.actionManager;
    m_services.trackSelection  = context.trackSelection;
    m_services.currentPlaylist = context.playlistSelection;
    m_guiInitialised           = true;
    m_coordinator->addGuard(std::make_unique<ActionGuard>(m_services.actions));
    // Establish input barriers before persistent setters can emit host callbacks.
    m_coordinator->addGuard(std::make_unique<PlaybackGuard>(blocksActivation));
    m_coordinator->addGuard(std::make_unique<SeekGuard>());
    auto browsing = std::make_unique<BrowsingGuard>(m_services.settings, context.layoutProvider, m_settingsPath);
    connect(browsing.get(), &BrowsingGuard::protectionFailed, m_coordinator.get(), &LockCoordinator::failProtection);
    m_coordinator->addGuard(std::move(browsing));
    auto playlists = std::make_unique<PlaylistGuard>(m_services.playlists, m_services.database);
    connect(playlists.get(), &PlaylistGuard::protectionFailed, m_coordinator.get(), &LockCoordinator::failProtection);
    m_coordinator->addGuard(std::move(playlists));
    if(m_services.actions) {
        m_toggle = new QAction{this};
        m_toggle->setObjectName(QString::fromLatin1(ToggleActionId));
        m_toggle->setCheckable(true);
        updateAction();
        auto* command = m_services.actions->registerAction(m_toggle, ToggleActionId);
        command->setAttribute(ProxyAction::UpdateText);
        command->setDescription(tr("Session Lock"));
        command->setCategories({tr("Playback")});
        if(auto* menu = m_services.actions->actionContainer(Constants::Menus::Playback)) {
            menu->addAction(command);
        }
        connect(m_toggle, &QAction::triggered, this, [this]() {
            if(m_coordinator->state() == LockCoordinator::State::RecoveryRequired) {
                m_coordinator->recover();
            }
            else {
                m_coordinator->setLocked(m_coordinator->state() != LockCoordinator::State::Locked, m_settings->scope());
            }
            updateAction();
        });
    }
    recoverWhenReady();
    return true;
}

void LockRuntime::recoverWhenReady()
{
    if(m_guiInitialised && m_playlistsReady) {
        // Finish host population callbacks before restoring persistent state.
        QTimer::singleShot(0, this, [this]() {
            if(m_coordinator->state() == LockCoordinator::State::Recovering) {
                m_coordinator->recover();
            }
        });
    }
}

void LockRuntime::updateAction()
{
    if(!m_toggle) {
        return;
    }
    using State = LockCoordinator::State;
    const auto state = m_coordinator->state();
    QString status;
    switch(state) {
        case State::Recovering: status = tr("Recovering"); break;
        case State::Unlocked: status = m_coordinator->lastError().isEmpty() ? tr("Unlocked") : tr("Unlocked — entry failed"); break;
        case State::Entering: status = tr("Locking"); break;
        case State::Locked: status = tr("Locked"); break;
        case State::Unlocking: status = tr("Unlocking"); break;
        case State::RecoveryRequired: status = tr("Recovery required — Retry"); break;
        case State::Shutdown: status = tr("Shutting down"); break;
    }
    m_toggle->setText(tr("Session Lock: %1").arg(status));
    m_toggle->setChecked(state == State::Locked);
    m_toggle->setEnabled(state == State::Unlocked || state == State::Locked || state == State::RecoveryRequired);
    const auto scope = m_settings ? m_settings->scope() : LockScope{};
    QStringList scopes;
    if(scope.playback) scopes.append(tr("playback"));
    if(scope.playlists) scopes.append(tr("playlists and queue"));
    const auto detail = m_coordinator->lastError().isEmpty()
                            ? (scopes.isEmpty() ? tr("No lock scopes selected. Configure Session Lock in Settings → Plugins.")
                               : tr("Protects %1. Activate again to unlock.").arg(scopes.join(tr(" and "))))
                            : m_coordinator->lastError();
    m_toggle->setStatusTip(detail);
    m_toggle->setToolTip(detail);
}

LockCoordinator* LockRuntime::coordinator() const
{
    return m_coordinator.get();
}

LockSettings* LockRuntime::settings() const { return m_settings.get(); }

QDialog* LockRuntime::createSettings(QWidget* parent)
{
    if(!m_settings) return nullptr;
    if(!m_dialog) m_dialog = new LockSettingsDialog{m_settings.get(), parent};
    return m_dialog;
}

const LockServices& LockRuntime::services() const
{
    return m_services;
}
} // namespace Fooyin::SessionLock
