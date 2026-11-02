// SPDX-License-Identifier: GPL-3.0-or-later
#include "contexts.h"
#include "lockcoordinator.h"
#include "lockruntime.h"
#include "locksettings.h"
#include "playlisthost.h"

#include <utils/actions/actionmanager.h>
#include <utils/actions/command.h>
#include <utils/settings/settingsmanager.h>

#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QMainWindow>
#include <QPushButton>
#include <QTest>

using namespace Fooyin;
using namespace Fooyin::SessionLock;
using namespace Fooyin::SessionLock::Tests;

namespace {
const QString CursorKey = QStringLiteral("Playlist/PlaybackFollowsCursor");
struct Host
{
    PlaylistHost playlists;
    QString settingsPath{playlists.directory.filePath(QStringLiteral("settings.ini"))};
    SettingsManager settings{settingsPath};
    QMainWindow window;
    ActionManager actions{&settings};
    LockRuntime runtime{playlists.directory.filePath(QStringLiteral("recovery.json")), settingsPath};

    Host()
    {
        settings.createSetting(CursorKey, true);
        actions.setMainWindow(&window);
        auto core = playlists.context();
        core.settingsManager = &settings;
        runtime.initialiseCore(core);
        auto gui = guiContext();
        gui.actionManager = &actions;
        runtime.initialiseGui(gui);
        runtime.coordinator()->recover();
    }

    QAction* toggle()
    {
        auto* command = actions.command(ToggleActionId);
        command->setCurrentContext(Context{Constants::Context::Global});
        return command->action();
    }
};
}

class LockScopeTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void scopes_data()
    {
        QTest::addColumn<bool>("playback");
        QTest::addColumn<bool>("playlists");
        QTest::newRow("both-default") << true << true;
        QTest::newRow("playback-only") << true << false;
        QTest::newRow("playlists-only") << false << true;
        QTest::newRow("neither") << false << false;
    }

    void scopes()
    {
        QFETCH(bool, playback);
        QFETCH(bool, playlists);
        Host host;
        auto* normal = host.playlists.handler->createPlaylist(QStringLiteral("Normal"));
        auto* prelocked = host.playlists.handler->createPlaylist(QStringLiteral("Prelocked"));
        host.playlists.handler->setPlaylistLocked(prelocked->id(), true);
        host.playlists.handler->savePlaylist(prelocked->id());
        QVERIFY(host.runtime.settings()->scope() == LockScope{});
        host.runtime.settings()->setScope({playback, playlists});
        const QStringList playbackIds{QStringLiteral("Playback.PlayPause"), QStringLiteral("Playback.Stop"),
                                      QStringLiteral("Seek.Backward.Large"), QStringLiteral("Playback.ABRepeat.Enable")};
        const QStringList playlistIds{QStringLiteral("Playlist.Lock"), QStringLiteral("Tracks.QueueNext"),
                                      QStringLiteral("File.NewPlaylist"), QStringLiteral("Edit.Sort.Preset.42")};
        std::vector<std::unique_ptr<QAction>> sources;
        for(const auto& id : playbackIds + playlistIds) {
            auto source = std::make_unique<QAction>();
            auto* command = host.actions.registerAction(source.get(), Id{id});
            command->setCurrentContext(Context{Constants::Context::Global});
            sources.push_back(std::move(source));
        }
        auto* toggle = host.toggle();
        toggle->trigger();
        QCOMPARE(host.runtime.coordinator()->state(), LockCoordinator::State::Locked);
        QVERIFY(toggle->isChecked());
        QCOMPARE(normal->isLocked(), playlists);
        QVERIFY(prelocked->isLocked());
        QCOMPARE(host.settings.value(CursorKey).toBool(), !playback);
        for(size_t i = 0; i < sources.size(); ++i) {
            QCOMPARE(sources[i]->isEnabled(), i < size_t(playbackIds.size()) ? !playback : !playlists);
        }
        toggle->trigger();
        QVERIFY(!normal->isLocked());
        QVERIFY(prelocked->isLocked());
        QVERIFY(host.settings.value(CursorKey).toBool());
        for(const auto& source : sources) QVERIFY(source->isEnabled());
        for(const auto& id : playbackIds + playlistIds) {
            host.actions.unregisterAction(sources.front().get(), Id{id});
            sources.erase(sources.begin());
        }
    }

    void dialogAppliesCurrentScopeAndCancelsPendingChanges()
    {
        Host host;
        auto* playlist = host.playlists.handler->createPlaylist(QStringLiteral("Editable"));
        auto* dialog = host.runtime.createSettings(&host.window);
        dialog->show();
        auto* playback = dialog->findChild<QCheckBox*>(QStringLiteral("SessionLock.LockPlayback"));
        auto* playlists = dialog->findChild<QCheckBox*>(QStringLiteral("SessionLock.LockPlaylists"));
        auto* buttons = dialog->findChild<QDialogButtonBox*>();
        QVERIFY(playback && playlists && buttons);
        QVERIFY(playback->isChecked());
        QVERIFY(playlists->isChecked());
        host.toggle()->trigger();
        QVERIFY(playlist->isLocked());
        playlists->setChecked(false);
        buttons->button(QDialogButtonBox::Apply)->click();
        QVERIFY(host.toggle()->isChecked());
        QVERIFY(!playlist->isLocked());
        QVERIFY(!host.settings.value(CursorKey).toBool());
        QVERIFY(host.runtime.settings()->scope() == (LockScope{true, false}));
        playback->setChecked(false);
        playlists->setChecked(true);
        buttons->button(QDialogButtonBox::Ok)->click();
        QVERIFY(host.toggle()->isChecked());
        QVERIFY(playlist->isLocked());
        QVERIFY(host.settings.value(CursorKey).toBool());
        dialog->show();
        QVERIFY(!playback->isChecked());
        QVERIFY(playlists->isChecked());
        playback->setChecked(true);
        playlists->setChecked(false);
        buttons->button(QDialogButtonBox::Cancel)->click();
        QVERIFY(host.runtime.settings()->scope() == (LockScope{false, true}));
        dialog->show();
        QVERIFY(!playback->isChecked());
        QVERIFY(playlists->isChecked());
        host.settings.storeSettings();
        SettingsManager restored{host.settingsPath};
        LockSettings restoredPreferences{&restored};
        QVERIFY(restoredPreferences.scope() == (LockScope{false, true}));
    }
};
QTEST_MAIN(LockScopeTest)
#include "lockscopetest.moc"
