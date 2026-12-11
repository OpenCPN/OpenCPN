/******************************************************************************
 * Project:  OpenCPN
 * Purpose:  AIS info GUI parts
 *
 ***************************************************************************
 *   Copyright (C) 2012 by David S. Register                               *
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
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 **************************************************************************/
#ifndef _AIS_INFO_GUI_H
#define _AIS_INFO_GUI_H

#include "o_sound/o_sound.h"
#include "model/ais_target_data.h"
#include "observable.h"

class AisInfoGui;             // forward
extern AisInfoGui* g_pAISGUI; /**< Global instance */

/**
 * Handles the AIS information GUI and sound alerts. Manages the display of AIS
 * information and handles audio alerts related to AIS targets.
 */
class AisInfoGui : public wxEvtHandler {
public:
  AisInfoGui();

  void ShowAisInfo(std::shared_ptr<const AisTargetData> palert_target);
  void PlayAISAlertSound(std::shared_ptr<const AisTargetData> palert_target);

  bool AIS_AlertPlaying(void) { return m_bAIS_AlertPlaying; };
  void OnSoundFinishedAISAudio(wxCommandEvent& event);

  bool m_bAIS_Audio_Alert_On;
  bool m_bAIS_AlertPlaying;
  int m_alarm_defer_count;
  int m_lastMMSI;
  wxDateTime m_lastMMSItime;

  o_sound::Sound* m_AIS_Sound;
  ObservableListener ais_info_listener;
  ObservableListener ais_touch_listener;
  ObservableListener ais_wp_listener;
  ObservableListener ais_new_track_listener;
  ObservableListener ais_del_track_listener;
};
#endif  // ais_info_gui
