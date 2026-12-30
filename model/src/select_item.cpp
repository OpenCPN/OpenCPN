/***************************************************************************
 *   Copyright (C) 2013 by David S. Register                               *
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

/**
 * \file
 *
 * Implement select_item.h -- a single, selected generic item.
 */

#include "model/select_item.h"

SelectItem::SelectItem()
    : m_slat(0),
      m_slon(0),
      m_slat2(0),
      m_slon2(0),
      m_seltype(0),
      m_bIsSelected(false),
      m_pData1(nullptr),
      m_pData2(nullptr),
      m_pData3(nullptr),
      m_Data4(0) {}

SelectItem::~SelectItem() {}

int SelectItem::GetUserData() { return m_Data4; }

void SelectItem::SetUserData(int data) { m_Data4 = data; }
