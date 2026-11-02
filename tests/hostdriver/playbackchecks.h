// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace Fooyin {
class ActionManager;
class PlayerController;
class WidgetProvider;
class SettingsManager;
}
class QWidget;
class QAction;
bool checkPlaybackInputs(Fooyin::WidgetProvider* provider, Fooyin::ActionManager* actions,
                         Fooyin::PlayerController* player, QWidget* playlist);
bool checkLockScopes(Fooyin::WidgetProvider* provider, Fooyin::SettingsManager* settings, QAction* toggle,
                     QWidget* playlist);
