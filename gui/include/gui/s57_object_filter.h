/**************************************************************************
 *   Copyright (C) 2026 Solarboaters                                        *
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
 **************************************************************************/

#ifndef S57_OBJECT_FILTER_H
#define S57_OBJECT_FILTER_H

#include <wx/dynarray.h>
class wxConfigBase;

/** Load chart object visibility, including classes discovered at runtime. */
void LoadS57ObjectFilters(wxConfigBase& config, wxArrayPtrVoid& objects);
/** Save chart object visibility without merging case-distinct class names. */
void SaveS57ObjectFilters(wxConfigBase& config, const wxArrayPtrVoid& objects);

#endif
