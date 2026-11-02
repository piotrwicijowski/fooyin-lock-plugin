// SPDX-License-Identifier: GPL-3.0-or-later
#include "locksettingsdialog.h"

#include "locksettings.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace Fooyin::SessionLock {
LockSettingsDialog::LockSettingsDialog(LockSettings* settings, QWidget* parent)
    : QDialog{parent}
    , m_settings{settings}
    , m_playback{new QCheckBox{tr("Lock playback"), this}}
    , m_playlists{new QCheckBox{tr("Lock playlists"), this}}
{
    setObjectName(QStringLiteral("SessionLock.Settings"));
    setWindowTitle(tr("Session Lock"));
    m_playback->setObjectName(QStringLiteral("SessionLock.LockPlayback"));
    m_playback->setToolTip(tr("Lock play, pause, stop, track changes, seeking, playback order, and A–B looping."));
    m_playlists->setObjectName(QStringLiteral("SessionLock.LockPlaylists"));
    m_playlists->setToolTip(tr("Lock playlist editing and queue management."));
    auto* layout = new QVBoxLayout{this};
    auto* description = new QLabel{tr("Choose what the Session Lock action protects."), this};
    description->setWordWrap(true);
    layout->addWidget(description);
    layout->addWidget(m_playback);
    layout->addWidget(m_playlists);
    auto* buttons = new QDialogButtonBox{QDialogButtonBox::Ok | QDialogButtonBox::Apply | QDialogButtonBox::Cancel, this};
    layout->addWidget(buttons);
    connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, &LockSettingsDialog::apply);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() { apply(); accept(); });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    resize(380, sizeHint().height());
}

void LockSettingsDialog::showEvent(QShowEvent* event)
{
    if(m_settings) {
        const auto scope = m_settings->scope();
        m_playback->setChecked(scope.playback);
        m_playlists->setChecked(scope.playlists);
    }
    QDialog::showEvent(event);
}

void LockSettingsDialog::apply()
{
    if(m_settings) m_settings->setScope({m_playback->isChecked(), m_playlists->isChecked()});
}
} // namespace Fooyin::SessionLock
