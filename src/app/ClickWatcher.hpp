// Calls back on any mouse click on the Mac, in this app or anywhere else: another app, the
// desktop, a window's title bar. The splash screen uses it to close on any click. Qt only
// sees clicks inside its own widgets, so this asks AppKit (ClickWatcher.mm).
#pragma once

#include <functional>

class ClickWatcher {
public:
  // starts watching; onClick runs on the main thread, for each mouse button press
  explicit ClickWatcher(std::function<void()> onClick);
  ~ClickWatcher();   // stops watching

  ClickWatcher(const ClickWatcher&) = delete;
  ClickWatcher& operator=(const ClickWatcher&) = delete;

private:
  void* m_global = nullptr;   // the AppKit monitor for clicks in other apps
  void* m_local = nullptr;    // and for clicks in this app (its title bars included)
};
