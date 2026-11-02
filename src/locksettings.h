// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "lockscope.h"

#include <QObject>
#include <QPointer>

namespace Fooyin {
class SettingsManager;
namespace SessionLock {
class LockSettings : public QObject
{
    Q_OBJECT
public:
    explicit LockSettings(SettingsManager* settings);
    [[nodiscard]] LockScope scope() const;
    void setScope(LockScope scope);

Q_SIGNALS:
    void scopeChanged();

private:
    QPointer<SettingsManager> m_settings;
    LockScope m_scope;
    bool m_updating{false};
};
} // namespace SessionLock
} // namespace Fooyin
