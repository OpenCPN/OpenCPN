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
 * iOS: top level windows as sheets (sheet_window.cpp) with a header bar
 * (sheet_header.cpp).
 */

#ifndef IOS_SHEET_WINDOW_H_
#define IOS_SHEET_WINDOW_H_

#include <QRect>

class QWidget;

/**
 * Qt property on a top level window: how it is shown, an IosSheetKind. Set
 * on the first show; a window without it has not been looked at yet.
 */
constexpr char kIosSheetKind[] = "ios_sheet";

/**
 * Qt property a window sets when it has a header row of its own (Options):
 * it is shown as a sheet, without a second header bar.
 */
constexpr char kIosOwnHeader[] = "ios_own_header";

/** Object name of the header bar of a sheet. */
constexpr char kIosSheetHeader[] = "ios_sheet_header";

/** Height of the header bar, in points. */
constexpr int kIosHeaderHeight = 64;

/** Object name of the OK button in the header bar. */
constexpr char kIosSheetOk[] = "ios_sheet_ok";

/** Property with the size a window asked for when it was shown. */
constexpr char kIosWantedSize[] = "ios_wanted_size";

/** How a top level window is shown. */
enum IosSheetKind {
  kIosSheetNone = 0,      ///< Left as it is, only kept on the screen.
  kIosSheetFull = 1,      ///< Sheet: the full width of a phone, at most
                          ///< 720 pt in the middle of an iPad.
  kIosSheetFloating = 2,  ///< A window that only shows something, or a
                          ///< floating pane: keeps its size and place.
};

/** True for the main window of OpenCPN. */
bool IosIsMainWindow(QWidget* window);

/**
 * The part of the screen a window may use: below the status bar and the
 * island, above the home indicator, in global coordinates.
 */
QRect IosUsableArea(QWidget* window);

/**
 * Decides the kind of a top level window on its first show, and gives a
 * sheet its header bar.
 */
void IosEnsureSheetHeader(QWidget* window);

/** Places the header bar of window again after a change of size. */
void IosPlaceSheetHeader(QWidget* window);

/** Gives the header bars of all windows the colours of the current look. */
void IosRestyleSheetHeaders();

/**
 * True while a dialog that was opened after window waits in ShowModal()
 * (modal_guard.cpp).
 */
bool IosUnderModal(QWidget* window);

/** True while window waits in ShowModal() (modal_guard.cpp). */
bool IosIsModal(QWidget* window);

/** Starts to follow modal dialogs (modal_guard.cpp). */
void IosStartModalGuard();

#endif  // IOS_SHEET_WINDOW_H_
