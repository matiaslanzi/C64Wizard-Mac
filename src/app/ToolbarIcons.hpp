// Colored icons for the Debug menu and toolbar: run, pause, stop and the three step commands.
// They are drawn here instead of taken from the style, whose media icons are plain black.
#pragma once

#include <QIcon>

namespace toolbaricons {

QIcon run();       // green triangle
QIcon pause();     // amber bars
QIcon stop();      // red square
QIcon stepOver();  // blue arc over an orange dot
QIcon stepInto();  // blue arrow down into an orange dot
QIcon stepOut();   // blue arrow up out of an orange dot

}  // namespace toolbaricons
