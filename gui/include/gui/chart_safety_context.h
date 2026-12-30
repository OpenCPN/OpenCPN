// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GUI_CHART_SAFETY_CONTEXT_H_
#define GUI_CHART_SAFETY_CONTEXT_H_

#include <atomic>
#include <cstdlib>

namespace ocpn::chart_safety {
// Fix this choice for the life of the process. The SENC, grid namespace
// and refinement pass must always agree on which geometry they use.
inline bool NativeRefinementEnabled() {
  static const bool enabled = [] {
    const char* value = std::getenv("OCPN_CHART_SAFETY_NATIVE_REFINEMENT");
    return value && value[0] == '1' && !value[1];
  }();
  return enabled;
}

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
