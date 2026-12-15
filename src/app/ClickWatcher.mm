// ClickWatcher (see ClickWatcher.hpp): two AppKit event monitors, one for clicks sent to other
// apps (a global monitor; mouse events need no Accessibility permission) and one for clicks in
// this app, including the parts of a window Qt never hears about, such as the title bar.
#include "ClickWatcher.hpp"

#include <QGuiApplication>

#include <memory>

#import <AppKit/AppKit.h>

namespace {
constexpr NSEventMask kClicks = NSEventMaskLeftMouseDown | NSEventMaskRightMouseDown | NSEventMaskOtherMouseDown;
}

ClickWatcher::ClickWatcher(std::function<void()> onClick) {
  // only the real Mac platform has AppKit windows; the offscreen tests have none
  if (QGuiApplication::platformName() != QLatin1String("cocoa")) return;
  // the blocks keep their own copy of the callback
  auto callback = std::make_shared<std::function<void()>>(std::move(onClick));
  id global = [NSEvent addGlobalMonitorForEventsMatchingMask:kClicks handler:^(NSEvent*) { (*callback)(); }];
  id local = [NSEvent addLocalMonitorForEventsMatchingMask:kClicks
                                                   handler:^NSEvent*(NSEvent* event) {
                                                     (*callback)();
                                                     return event;   // the click still does what it does
                                                   }];
  m_global = (__bridge_retained void*)global;
  m_local = (__bridge_retained void*)local;
}

ClickWatcher::~ClickWatcher() {
  for (void* monitor : {m_global, m_local})
    if (monitor) [NSEvent removeMonitor:(__bridge_transfer id)monitor];
}
