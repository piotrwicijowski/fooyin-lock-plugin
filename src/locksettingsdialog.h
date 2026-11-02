// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>
#include <QPointer>

class QCheckBox;
class QShowEvent;

namespace Fooyin::SessionLock {
class LockSettings;
class LockSettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit LockSettingsDialog(LockSettings* settings, QWidget* parent = nullptr);

protected:
    void showEvent(QShowEvent* event) override;

private:
    void apply();
    QPointer<LockSettings> m_settings;
    QCheckBox* m_playback;
    QCheckBox* m_playlists;
};
} // namespace Fooyin::SessionLock
