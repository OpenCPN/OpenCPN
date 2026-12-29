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
 * Functions of the iOS app layer that the core calls. The iOS app layer is
 * in ios/.
 */

#ifndef IOS_HOOKS_H_
#define IOS_HOOKS_H_

#ifdef __OCPN__IOS__

void ocpnios_HideBusyHud();
void ocpnios_ShowBusyHud();
void ocpnios_ShowStartupBusy();
void ocpnios_WaitUntilActive();

/** Offers the file at path (UTF-8) in the iOS share sheet. */
void IosShareFile(const char* path);

#endif  // __OCPN__IOS__

#endif  // IOS_HOOKS_H_
