/**************************************************************************
 *   Copyright (C) 2026 by Xander Burchartz                                *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

/**
 * \file
 *
 * iOS: colours of the interface around the chart (ui_look.mm).
 */

#ifndef IOS_UI_LOOK_H_
#define IOS_UI_LOOK_H_

class QWidget;

/** Looks of the interface; the chart keeps OpenCPN's colour scheme. */
enum OcpnIosUiLook { kUiLight = 0, kUiDark = 1, kUiDusk = 2, kUiNight = 3 };

/** True when the system is in dark mode. */
bool IosSystemDark();

/**
 * Colours of the main window and its status bar, and the style of the iOS
 * status bar (clock, battery), which is hidden in dusk and night.
 */
void IosApplyUiLook(QWidget* main_window, OcpnIosUiLook look);

#endif  // IOS_UI_LOOK_H_
