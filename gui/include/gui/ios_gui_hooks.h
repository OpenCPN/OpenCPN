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
 * Functions of the iOS app layer (ios/) that the GUI calls with GUI types.
 * See model/ios_hooks.h for the others.
 */

#ifndef IOS_GUI_HOOKS_H_
#define IOS_GUI_HOOKS_H_

#ifdef __OCPN__IOS__

#include <functional>

class ArrayOfCDI;
class options;
class wxAuiManager;
class wxButton;
class wxConfigBase;
class wxDC;
class wxGrid;
class wxGridCellRenderer;
class wxSizer;
class wxString;
class wxWindow;
class wxFrame;
enum class ConnState;

void ocpnios_FloatPluginPanes(wxAuiManager* mgr);

/**
 * Maps a path into the shared data of an earlier app bundle onto the shared
 * data of the current bundle, if that file exists.
 */
void ocpnios_MapBundleDataPath(wxString& val);

/**
 * Maps a chart directory (with its "^" suffix) that no longer exists, in an
 * earlier data container of the app, onto the current container, if the
 * directory exists there, and counts it in nAdjustChartDirs. The earlier
 * container is the one saved in config by the previous run; without a saved
 * one, any container. Saves the current container in config.
 * @return false if the directory is in dirs already and must be dropped; it
 * is counted in nAdjustChartDirs then.
 */
bool ocpnios_MapContainerChartDir(wxConfigBase& config, const ArrayOfCDI& dirs,
                                  wxString& dirname, int& nAdjustChartDirs);

/**
 * Shows the welcome message as an iOS alert with Agree and Cancel.
 * @return true when the user agrees.
 */
bool ocpnios_ShowNavWarning(const wxString& title, const wxString& message);

/** Applies the colours of the current scheme to the frame and its children. */
void IosApplySchemeColors(wxFrame* frame);

/** Called once at the end of the startup sequence (OnInitTimer, last step). */
void IosOnStartupDone();

/**
 * Call on_tap(row, col) for a tap on a cell of the grid: finger down and up
 * at the same place. Takes the left mouse events of the grid window, so the
 * grid sends no cell click of its own and a drag selects nothing. With
 * on_delete, a swipe to the left that starts on a row shows a red delete
 * button at the end of that row; a tap on the button calls on_delete(row),
 * a touch elsewhere on the grid takes the button away.
 */
void ocpnios_BindCellTap(wxGrid* grid, std::function<void(int, int)> on_tap,
                         std::function<void(int)> on_delete = nullptr);

/**
 * A grid cell renderer that draws the cell values "1" and "" as a switch
 * that is on or off. The caller gets one reference, for
 * wxGridCellAttr::SetRenderer().
 */
wxGridCellRenderer* ocpnios_NewSwitchCellRenderer();

/**
 * A grid cell renderer for column 1 of the connection list: the first line
 * of the cell value, and in grey below it the rest and the value of the
 * state column. The caller gets one reference, for
 * wxGridCellAttr::SetRenderer().
 */
wxGridCellRenderer* ocpnios_NewConnectionTextRenderer();

/**
 * Show a button as a row under a list: flat, white, the label at the left
 * with a plus sign before it and without three dots after it.
 */
void ocpnios_RowButtonLook(wxButton* button);

/**
 * Show a button as a row of its own: flat, white, round corners, the label
 * at the left.
 */
void ocpnios_NavRowLook(wxButton* button);

/**
 * Adds the header row of the Options dialog to @p sizer: a back button and
 * the name of the category. With it the dialog shows either its list of
 * categories or the page of one category.
 */
void IosOptionsCreateHeader(options* dialog, wxSizer* sizer, int border);

/** Shows the list of categories of the Options dialog. */
void IosOptionsShowList(options* dialog);

/**
 * Show a list and the row under it as one card: no frame around the list,
 * round corners at the top of the list and at the bottom of the row, and
 * at the top of the row while the list is hidden. The corners get the
 * colour of the parent of the two windows.
 */
void ocpnios_CardLook(wxWindow* list, wxWindow* last_row);

/** The state of a connection as a short word, empty when there is none. */
wxString ocpnios_ConnStateWord(ConnState state);

/**
 * Draws the message ws of a data monitor entry on the two text lines below
 * its source line at y, shortened to the width of win. line_height is the
 * height of one entry: three text lines.
 */
void IosDrawTtyMessage(wxWindow* win, wxDC& dc, const wxString& ws, int y,
                       int line_height);

#endif  // __OCPN__IOS__

#endif  // IOS_GUI_HOOKS_H_
