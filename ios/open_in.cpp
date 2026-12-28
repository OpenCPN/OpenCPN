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
 * iOS: handle the files shared with OpenCPN (open_in.mm receives them), one
 * at a time, once the app has started and nothing modal is open.
 *
 * - GPX is imported as MyApp::OpenFile() does with a file opened on the
 *   desktop.
 * - Charts (.kap, .mbtiles, or a .zip with .kap, .mbtiles or .000 files,
 *   also in folders) go into a folder of their own in Documents/Charts. That
 *   folder is added to the chart folders unless a listed folder holds it,
 *   then the chart database is updated and the view goes to the new charts.
 *   A folder with the same files as one shared earlier is used as it is;
 *   nothing is replaced.
 */

#include "gl_headers.h"  // Must come before anything using GL stuff

#include <deque>
#include <functional>
#include <memory>
#include <thread>

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTimer>

#include <wx/log.h>
#include <wx/wfstream.h>
#include <wx/xml/xml.h>
#include <wx/zipstrm.h>

#include "chartdb.h"
#include "chcanv.h"
#include "gui_lib.h"
#include "model/georef.h"
#include "model/gui_vars.h"
#include "navutil.h"
#include "ocpn_app.h"
#include "ocpn_frame.h"
#include "options.h"

bool IosOpenInQueued(const std::string& staged);

namespace {

const QDateTime kStart = QDateTime::currentDateTime();
std::deque<QString> s_pending;  // files from open_in.mm, oldest first
QTimer* s_timer = nullptr;
bool s_busy = false;

QString Documents() {
  return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

QString Staging() { return QDir::tempPath() + "/ocpn-open-in"; }

void Message(const wxString& text) {
  wxLogMessage("Open in: %s", text);
  OCPNMessageBox(gFrame, text, "OpenCPN", wxOK);
}

/** The staged copy and its folder (Staging()/<uuid>/name). */
void RemoveStaged(const QString& staged) {
  const QFileInfo dir(QFileInfo(staged).absolutePath());
  const QString staging = QDir(Staging()).canonicalPath();
  if (!staging.isEmpty() && dir.dir().canonicalPath() == staging)
    QDir(dir.absoluteFilePath()).removeRecursively();
}

bool SameContents(const QString& a, const QString& b) {
  QFile fa(a), fb(b);
  if (fa.size() != fb.size() || !fa.open(QIODevice::ReadOnly) ||
      !fb.open(QIODevice::ReadOnly))
    return false;
  while (!fa.atEnd())
    if (fa.read(1 << 20) != fb.read(1 << 20)) return false;
  return true;
}

/** "name" -> "name (n)" */
QString Numbered(const QString& name, int n) {
  return n < 2 ? name : name + QString(" (%1)").arg(n);
}

/** Started, and nothing open that it would interrupt: a modal window, a
 * menu, Options (its list of chart folders would be applied over the new
 * one) or a chart database update. */
bool Ready() {
  return gFrame && g_bDeferredInitDone && !QApplication::activeModalWidget() &&
         !QApplication::activePopupWidget() &&
         !(g_options && g_options->IsShown()) &&
         !(ChartData && ChartData->IsBusy());
}

// ---- GPX ------------------------------------------------------------------

bool IsGpx(const QString& path) {
  wxLogNull quiet;
  wxXmlDocument doc;
  return doc.Load(wxString::FromUTF8(path.toUtf8().constData())) &&
         doc.GetRoot() && doc.GetRoot()->GetName().Lower() == "gpx";
}

void OpenGpx(const QString& staged) {
  if (!IsGpx(staged)) {
    Message(_("Unknown file"));
    return;
  }
  // OpenFile() shows its own message when the file cannot be read.
  if (wxGetApp().OpenFile(staged.toStdString())) Message(_("GPX imported"));
}

// ---- Charts ---------------------------------------------------------------

bool IsChartExt(const QString& ext) {
  const QString e = ext.toLower();
  return e == "kap" || e == "mbtiles" || e == "000";
}

/**
 * Unpack a zip into dir; entries outside it ("..", absolute) are skipped.
 * Returns the number of chart files in it, or -1 when it cannot be read or
 * written.
 */
int Unzip(const QString& zip, const QString& dir) {
  wxLogNull quiet;
  wxFFileInputStream in(wxString::FromUTF8(zip.toUtf8().constData()));
  if (!in.IsOk()) return -1;
  wxZipInputStream z(in);
  if (!z.IsOk()) return -1;
  int charts = 0;
  bool any = false;
  for (std::unique_ptr<wxZipEntry> e(z.GetNextEntry()); e;
       e.reset(z.GetNextEntry())) {
    any = true;
    const QString name =
        QString::fromUtf8(e->GetName(wxPATH_UNIX).utf8_str().data());
    if (name.isEmpty() || name.startsWith('/') ||
        name.split('/').contains("..") || name.startsWith("__MACOSX"))
      continue;
    const QString out = dir + "/" + name;
    if (e->IsDir()) {
      QDir().mkpath(out);
      continue;
    }
    QDir().mkpath(QFileInfo(out).absolutePath());
    wxFFileOutputStream os(wxString::FromUTF8(out.toUtf8().constData()));
    if (!os.IsOk()) return -1;
    os.Write(z);
    const wxStreamError read = z.GetLastError();
    if (os.GetLastError() != wxSTREAM_NO_ERROR || !os.Close() ||
        (read != wxSTREAM_NO_ERROR && read != wxSTREAM_EOF))
      return -1;
    if (IsChartExt(QFileInfo(name).suffix())) charts++;
  }
  if (z.GetLastError() != wxSTREAM_EOF) return -1;  // not read to the end
  return any ? charts : -1;
}

/** All files below dir, relative to it. */
QStringList FilesBelow(const QString& dir) {
  QStringList out;
  const auto filter = QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot;
  for (const QFileInfo& fi : QDir(dir).entryInfoList(filter)) {
    if (fi.isDir())
      for (const QString& s : FilesBelow(fi.absoluteFilePath()))
        out << fi.fileName() + "/" + s;
    else
      out << fi.fileName();
  }
  return out;
}

/**
 * Move the staged folder to Documents/Charts/<base>, or use a folder there
 * that holds the same files (an earlier share).
 */
QString ChartFolderFor(const QString& staged, const QString& base) {
  const QString charts = Documents() + "/Charts";
  const QStringList files = FilesBelow(staged);
  for (int n = 1; n < 1000; n++) {
    const QString c = charts + "/" + Numbered(base, n);
    if (!QFileInfo::exists(c)) {
      QDir().mkpath(charts);
      return QDir().rename(staged, c) ? c : QString();
    }
    bool same = QFileInfo(c).isDir() && !files.isEmpty() &&
                FilesBelow(c).size() == files.size();
    for (const QString& f : files)
      if (same && !SameContents(staged + "/" + f, c + "/" + f)) same = false;
    if (same) {
      QDir(staged).removeRecursively();
      return c;
    }
  }
  return QString();
}

bool Below(const QString& path, const QString& dir) {
  const QString p = QDir(path).canonicalPath();
  const QString d = QDir(dir).canonicalPath();
  return !d.isEmpty() && (p == d || p.startsWith(d + "/"));
}

/**
 * Fits the view to box at once. MyFrame::CenterView() moves the view in an
 * animation that, when started here, left the view where it was.
 */
void ShowBox(const LLBBox& box) {
  ChartCanvas* cc = gFrame->GetPrimaryCanvas();
  double width, height;
  DistanceBearingMercator(box.GetMinLat(), box.GetMinLon(), box.GetMinLat(),
                          box.GetMaxLon(), nullptr, &width);
  DistanceBearingMercator(box.GetMinLat(), box.GetMinLon(), box.GetMaxLat(),
                          box.GetMinLon(), nullptr, &height);
  int ww, wh;
  cc->GetSize(&ww, &wh);
  double ppm = cc->GetVPScale();
  if (width > 0 && height > 0)
    ppm = wxMin(0.9 * wxMin(ww / (width * 1852), wh / (height * 1852)),
                1.0);  // at most 1 pixel per metre, as MyFrame::CenterView()
  cc->SetViewPoint((box.GetMinLat() + box.GetMaxLat()) / 2,
                   (box.GetMinLon() + box.GetMaxLon()) / 2, ppm,
                   cc->GetVPSkew(), cc->GetVPRotation());
  cc->ReloadVP();
}

/**
 * The view on the charts in folder, once they are in the chart database;
 * then the message.
 */
void CenterOnCharts(const QString& folder, int tries,
                    std::function<void()> done) {
  LLBBox box;
  int matched = 0;
  const QString prefix = QDir(folder).canonicalPath() + "/";
  for (int i = 0; ChartData && i < ChartData->GetChartTableEntries(); i++) {
    const ChartTableEntry& e = ChartData->GetChartTableEntry(i);
    const QString path =
        QFileInfo(QString::fromUtf8(e.GetFullSystemPath().utf8_str().data()))
            .canonicalFilePath();
    if (!path.startsWith(prefix)) continue;
    LLBBox one;
    one.Set(e.GetLatMin(), e.GetLonMin(), e.GetLatMax(), e.GetLonMax());
    box.Expand(one);
    matched++;
  }
  if (!box.GetValid() && tries > 0) {
    QTimer::singleShot(250, qApp, [folder, tries, done]() {
      CenterOnCharts(folder, tries - 1, done);
    });
    return;
  }
  wxLogMessage("Open in: view on %d charts", matched);
  if (matched == 0) {
    Message(_("Charts not added"));
  } else {
    if (gFrame && gFrame->GetPrimaryCanvas()) ShowBox(box);
    Message(_("Charts added"));
  }
  done();
}

/** Waits until the chart database update has finished; the next file waits
 * for it too (Ready()). */
void AfterChartUpdate(const QString& folder, std::function<void()> done) {
  if (ChartData && ChartData->IsBusy()) {
    QTimer::singleShot(250, qApp,
                       [folder, done]() { AfterChartUpdate(folder, done); });
    return;
  }
  CenterOnCharts(folder, 20, done);
}

/**
 * Off the main thread: unpacked or moved into a folder of its own in
 * Documents/Charts. Returns that folder; empty when there are no charts in
 * it (*no_charts set) or it could not be read or written.
 */
QString StageCharts(const QString& staged, bool zip, bool* no_charts) {
  const QFileInfo fi(staged);
  const QString hold = fi.absolutePath() + "/charts";
  QDir().mkpath(hold);
  *no_charts = false;
  if (zip) {
    const int charts = Unzip(staged, hold);
    if (charts <= 0) {
      *no_charts = charts == 0;
      return QString();
    }
  } else if (!QFile::rename(staged, hold + "/" + fi.fileName())) {
    // The staged file is a copy of our own: moved, not copied again.
    return QString();
  }
  return ChartFolderFor(hold, fi.completeBaseName());
}

void AddStagedCharts(const QString& folder, bool no_charts,
                     std::function<void()> done);

/** Called once Ready(): the chart folders are changed and the chart database
 * is updated. */
void AddFolder(const QString& folder, std::function<void()> done) {
  wxLogMessage("Open in: charts in %s", folder.toUtf8().constData());
  // Only a listed folder that holds the new one is read again; when none
  // does, the new folder is added.
  ArrayOfCDI dirs = ChartData->GetChartDirArray();
  bool held = false;
  for (size_t i = 0; i < dirs.GetCount(); i++) {
    if (Below(folder, QString::fromUtf8(dirs[i].fullpath.utf8_str().data()))) {
      dirs[i].magic_number = "";
      held = true;
    }
  }
  if (!held) {
    ChartDirInfo cdi;
    cdi.fullpath = wxString::FromUTF8(folder.toUtf8().constData());
    dirs.Add(cdi);
  }
  // As MyFrame::UpdateChartDatabaseInplace() does, which is not used: it stops
  // the frame timers and does not start them again.
  gFrame->InvalidateAllQuilts();
  ChartData->PurgeCache();
  ChartData->UpdateChartDatabaseInplace(dirs, false, nullptr);
  // Saved as Options > Charts does, or the folder is gone after a restart.
  if (pConfig) pConfig->UpdateChartDirs(dirs);
  QTimer::singleShot(250, qApp,
                     [folder, done]() { AfterChartUpdate(folder, done); });
}

void AddStagedCharts(const QString& folder, bool no_charts,
                     std::function<void()> done) {
  if (no_charts) {
    Message(_("Unknown file"));
    done();
    return;
  }
  if (folder.isEmpty() || !ChartData || !gFrame) {
    Message(_("Charts not added"));
    done();
    return;
  }
  // Options or a modal window may have opened while the file was unpacked.
  if (!Ready()) {
    QTimer::singleShot(
        500, qApp, [folder, done]() { AddStagedCharts(folder, false, done); });
    return;
  }
  AddFolder(folder, done);
}

void AddCharts(const QString& staged, bool zip, std::function<void()> done) {
  std::thread([staged, zip, done]() {
    bool no_charts = false;
    const QString folder = StageCharts(staged, zip, &no_charts);
    QMetaObject::invokeMethod(
        qApp,
        [folder, no_charts, done]() {
          AddStagedCharts(folder, no_charts, done);
        },
        Qt::QueuedConnection);
  }).detach();
}

// ---- Queue ----------------------------------------------------------------

/** Returns false when the work goes on off the main thread; done is called
 * after it. */
bool Handle(const QString& staged, std::function<void()> done) {
  const QString ext = QFileInfo(staged).suffix().toLower();
  wxLogMessage("Open in: %s",
               QFileInfo(staged).fileName().toUtf8().constData());
  const QString charts = Documents() + "/Charts";
  const QString folder = QFileInfo(staged).absolutePath();
  if ((ext == "kap" || ext == "mbtiles") && Below(folder, charts) &&
      !Below(charts, folder)) {
    // Not a copy: already in a folder in Documents/Charts (open_in.mm).
    AddStagedCharts(folder, false, done);
    return false;
  }
  if (ext == "kap" || ext == "mbtiles" || ext == "zip") {
    // Only our own copies are moved or unpacked.
    if (!Below(folder, Staging())) {
      Message(_("Charts not added"));
      return true;
    }
    AddCharts(staged, ext == "zip", done);
    return false;
  }
  if (ext == "gpx")
    OpenGpx(staged);
  else
    Message(_("Unknown file"));
  return true;
}

void Tick() {
  if (s_busy || s_pending.empty() || !Ready()) return;
  s_busy = true;
  const QString staged = s_pending.front();
  s_pending.pop_front();
  auto finish = [staged]() {
    RemoveStaged(staged);
    s_busy = false;
    if (s_pending.empty() && s_timer) s_timer->stop();
  };
  if (Handle(staged, finish)) finish();
}

}  // namespace

/** False when the application object does not exist yet; open_in.mm then
 * tries again. */
bool IosOpenInQueued(const std::string& staged) {
  if (!qApp) return false;
  if (!s_timer) {
    // First file of this run: copies left by an earlier run go.
    for (const QFileInfo& fi :
         QDir(Staging()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot))
      if (fi.lastModified() < kStart)
        QDir(fi.absoluteFilePath()).removeRecursively();
    s_timer = new QTimer(qApp);
    s_timer->setInterval(500);
    QObject::connect(s_timer, &QTimer::timeout, qApp, &Tick);
  }
  s_pending.push_back(QString::fromStdString(staged));
  if (!s_timer->isActive()) s_timer->start();
  return true;
}
