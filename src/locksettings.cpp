// SPDX-License-Identifier: GPL-3.0-or-later
#include "locksettings.h"

#include <utils/settings/settingsmanager.h>

#include <QScopedValueRollback>

namespace Fooyin::SessionLock {
namespace {
constexpr auto PlaybackKey = "SessionLock/LockPlayback";
constexpr auto PlaylistsKey = "SessionLock/LockPlaylists";
}

LockSettings::LockSettings(SettingsManager* settings)
    : m_settings{settings}
{
    if(m_settings) {
        m_settings->createSetting(PlaybackKey, true);
        m_settings->createSetting(PlaylistsKey, true);
        m_scope = {m_settings->value(PlaybackKey).toBool(), m_settings->value(PlaylistsKey).toBool()};
        const auto refresh = [this]() {
            if(!m_updating) {
                const LockScope scope{m_settings->value(PlaybackKey).toBool(), m_settings->value(PlaylistsKey).toBool()};
                if(scope != m_scope) {
                    m_scope = scope;
                    Q_EMIT scopeChanged();
                }
            }
        };
        m_settings->subscribe(PlaybackKey, this, refresh);
        m_settings->subscribe(PlaylistsKey, this, refresh);
    }
}

LockScope LockSettings::scope() const { return m_scope; }

void LockSettings::setScope(LockScope scope)
{
    if(scope == m_scope) return;
    {
        const QScopedValueRollback updating{m_updating, true};
        if(m_settings) {
            m_settings->set(PlaybackKey, scope.playback);
            m_settings->set(PlaylistsKey, scope.playlists);
        }
        m_scope = scope;
    }
    Q_EMIT scopeChanged();
}
} // namespace Fooyin::SessionLock
