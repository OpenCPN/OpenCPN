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
 * iOS: work around an accessibility crash in Qt 6.12.0.
 *
 * With iOS accessibility active, destroying a button crashes in Qt 6.12.0:
 * the ObjectDestroyed event reaches QIOSPlatformAccessibility, which asks the
 * role of the half destroyed object (QAccessibleButton::role from
 * QWidget::~QWidget). Qt fixed this in 6.12.1 (qtbase 0142eda401, "iOS: Don't
 * try to read role of destroyed a11y object"). Before that version, the
 * ObjectDestroyed events are not passed on to the platform; all other
 * accessibility events are.
 */

#include <QAccessible>
#include <QtGlobal>

#if QT_VERSION < QT_VERSION_CHECK(6, 12, 1)

namespace {

QAccessible::UpdateHandler g_prev_handler = nullptr;

// Called on the GUI thread only. Not reentrant: it swaps the handler while it
// passes an event on.
void FilterAccessibilityUpdate(QAccessibleEvent* event) {
  if (event->type() == QAccessible::ObjectDestroyed) return;
  if (g_prev_handler) {
    g_prev_handler(event);
    return;
  }
  // Without a handler, Qt passes the event on to the platform itself.
  QAccessible::installUpdateHandler(nullptr);
  QAccessible::updateAccessibility(event);
  QAccessible::installUpdateHandler(FilterAccessibilityUpdate);
}

// installUpdateHandler() only sets a static pointer, so it can run before the
// QApplication exists.
struct Installer {
  Installer() {
    g_prev_handler =
        QAccessible::installUpdateHandler(FilterAccessibilityUpdate);
  }
} g_installer;

}  // namespace

#endif
