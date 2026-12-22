#pragma once
// The app's general preferences, each with its key and default in one place: the windows, the
// editors and the Preferences dialog all read and store them here. (Subjects with a module of their
// own keep theirs: ToolPaths, ThemeManager, SampleLibrary, Keybindings, UltimateSettings.)

#include "c64core/SourceTools.hpp"

#include <QStringList>

namespace settings {

bool showSplash();   // the splash screen at startup; on by default
void setShowSplash(bool on);

bool minimap();   // beside the source editors; on by default
void setMinimap(bool on);

// BASIC listings in uppercase and graphics, as the C64 shows them; on by default
bool basicUppercase();
void setBasicUppercase(bool on);

// Edit > Re-indent for assembler sources, and whether saving does it too (off by default)
c64::kickass::FormatOptions asmFormat();
void setAsmFormat(const c64::kickass::FormatOptions& options);
bool asmFormatOnSave();
void setAsmFormatOnSave(bool on);

// File > Open Recent, the newest first
QStringList recentProjects();
void addRecentProject(const QString& path);
void clearRecentProjects();

}  // namespace settings
