// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <core/plugins/coreplugincontext.h>
#include <gui/plugins/guiplugincontext.h>

namespace Fooyin::SessionLock::Tests {
template<typename Context = CorePluginContext>
inline Context coreContext()
{
    // fooyin 0.15.1 adds a script context after the database pool.
    if constexpr(requires { &Context::scriptContext; }) {
        return {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                {}, {}, nullptr, {}, {}, nullptr};
    }
    else {
        return {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, {}, {}, nullptr, {}, {}};
    }
}

inline GuiPluginContext guiContext()
{
    return {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
            nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
}
} // namespace Fooyin::SessionLock::Tests
