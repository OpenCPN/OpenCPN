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

#include <wx/wx.h>
#include <wx/fileconf.h>
#include <wx/sstream.h>
#include <gtest/gtest.h>
#include "s52s57.h"
#include "s57_object_filter.h"

namespace {
class ObjectFilterTest : public testing::Test {
protected:
  wxArrayPtrVoid objects;
  void TearDown() override { Clear(); }
  void Clear() {
    for (auto object : objects) free(object);
    objects.Clear();
  }
  void Add(const char* name, int visibility) {
    auto object = static_cast<OBJLElement*>(calloc(1, sizeof(OBJLElement)));
    memcpy(object->OBJLName, name, OBJL_NAME_LEN);
    object->nViz = visibility;
    objects.Add(object);
  }
  int Visibility(const char* name) {
    for (auto object : objects) {
      auto element = static_cast<OBJLElement*>(object);
      if (memcmp(element->OBJLName, name, OBJL_NAME_LEN) == 0)
        return element->nViz;
    }
    return -1;
  }
  wxString Save() {
    wxStringInputStream input("");
    wxFileConfig config(input);
    SaveS57ObjectFilters(config, objects);
    wxStringOutputStream output;
    config.Save(output);
    return output.GetString();
  }
  void Load(const wxString& saved) {
    wxStringInputStream input(saved);
    wxFileConfig config(input);
    LoadS57ObjectFilters(config, objects);
  }
};

TEST_F(ObjectFilterTest, InlandClassesDoNotOverwriteStandardVisibility) {
  Add("BCNLAT", 0);
  Add("BOYLAT", 0);
  Add("bcnlat", 1);
  Add("boylat", 1);
  auto saved = Save();
  Clear();
  Add("BCNLAT", 1);
  Add("BOYLAT", 1);
  Load(saved);
  EXPECT_EQ(Visibility("BCNLAT"), 0);
  EXPECT_EQ(Visibility("BOYLAT"), 0);
  EXPECT_EQ(Visibility("bcnlat"), 1);
  EXPECT_EQ(Visibility("boylat"), 1);
}

TEST_F(ObjectFilterTest, DisabledRuntimeClassSurvivesRepeatedRestart) {
  Add("BCNLAT", 1);
  Add("bcnlat", 0);
  Add("notmrk", 0);
  for (int restart = 0; restart < 3; ++restart) {
    auto saved = Save();
    Clear();
    Add("BCNLAT", 1);
    Load(saved);
    EXPECT_EQ(Visibility("BCNLAT"), 1);
    EXPECT_EQ(Visibility("bcnlat"), 0);
    EXPECT_EQ(Visibility("notmrk"), 0);
  }
}

TEST_F(ObjectFilterTest, LegacySettingsRemainReadable) {
  Add("BCNLAT", 1);
  Load("[Settings/ObjectFilter]\nvizBCNLAT=0\nviznotmrk=0\n");
  EXPECT_EQ(Visibility("BCNLAT"), 0);
  EXPECT_EQ(Visibility("notmrk"), 0);
}

TEST_F(ObjectFilterTest, StandardSettingsKeepLegacyKeys) {
  Add("BCNLAT", 0);
  EXPECT_TRUE(Save().Contains("vizBCNLAT=0"));
}
TEST_F(ObjectFilterTest, MixedCaseNamesAndInsertionOrderRemainDistinct) {
  Add("bCnLaT", 0);
  Add("bcnlat", 1);
  Add("BCNLAT", 0);
  auto saved = Save();
  Clear();
  Load(saved);
  EXPECT_EQ(objects.GetCount(), 3u);
  EXPECT_EQ(Visibility("bCnLaT"), 0);
  EXPECT_EQ(Visibility("bcnlat"), 1);
  EXPECT_EQ(Visibility("BCNLAT"), 0);
}

TEST_F(ObjectFilterTest, SavingMigratesLegacyEntries) {
  wxStringInputStream input("[Settings/ObjectFilter]\nviznotmrk=0\n");
  wxFileConfig config(input);
  LoadS57ObjectFilters(config, objects);
  static_cast<OBJLElement*>(objects.Item(0))->nViz = 1;
  SaveS57ObjectFilters(config, objects);
  EXPECT_EQ(config.GetNumberOfEntries(), 1u);
  EXPECT_FALSE(config.HasEntry("viznotmrk"));
  Clear();
  LoadS57ObjectFilters(config, objects);
  EXPECT_EQ(Visibility("notmrk"), 1);
}

TEST_F(ObjectFilterTest, IgnoresMalformedKeysAndValues) {
  Load(
      "[Settings/ObjectFilter]\nviz=0\nvizABC=0\nvizABCDEFG=0\n"
      "viz_00=0\nviz_000000000000=0\nviz_zzzzzzzzzzzz=0\n"
      "vizBCNLAT=invalid\n");
  EXPECT_TRUE(objects.IsEmpty());
}
}  // namespace
