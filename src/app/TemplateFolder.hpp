#pragma once
// Where the user's templates for new sources are (c64core/Templates.hpp): a Templates folder
// in the app's Application Support folder, or C64W_TEMPLATES_DIR (tests, and anyone who wants
// them elsewhere). New Project and New File read it; Preferences shows and resets it.

#include "c64core/Templates.hpp"

#include <QString>

namespace templatefolder {

// ~/Library/Application Support/C64Wizard/C64Wizard/Templates, or $C64W_TEMPLATES_DIR.
QString path();
// The source for a new project's main file or a new file, from the folder when it has one.
std::string source(c64::templates::Kind kind, c64::MachineType machine, const std::string& model, const std::string& title);
// Fills the folder with the default templates: the missing ones, or all of them (reset).
bool prepare(bool reset, QString* error = nullptr);
// Makes the folder (with any missing defaults) and shows it in the Finder.
bool reveal(QString* error = nullptr);

}  // namespace templatefolder
