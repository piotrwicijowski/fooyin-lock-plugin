// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace Fooyin::SessionLock {
struct LockScope
{
    bool playback{true};
    bool playlists{true}; // Includes queue management.

    bool operator==(const LockScope&) const = default;
};
} // namespace Fooyin::SessionLock
