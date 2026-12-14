// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GUI_CHART_SAFETY_CONTEXT_H_
#define GUI_CHART_SAFETY_CONTEXT_H_

#include <atomic>

namespace ocpn::chart_safety {
// Workers cannot read the focused wx canvas or inspect a rebuilding chart DB.
// A GUI refresh publishes a group only after its caches have been reconciled.
// A worker spanning a change must discard its answer even if the group number
// has since changed back.
class ChartContext {
public:
  void Invalidate() { ++revision; }
  unsigned Revision() const { return revision.load(); }
  int Group() const { return group.load(); }
  bool Current(unsigned token) const {
    return published.load() == token && token == Revision();
  }
  void RequestRefresh() { refresh.store(true); }
  bool RefreshPending() const { return refresh.load(); }
  void Publish(unsigned token, int index) {
    group.store(index);
    published.store(token);
    refresh.store(false);
  }

private:
  std::atomic<bool> refresh{false};
  std::atomic<unsigned> revision{1};
  std::atomic<unsigned> published{0};
  std::atomic<int> group{0};
};
inline ChartContext chart_context;
}  // namespace ocpn::chart_safety
#endif
