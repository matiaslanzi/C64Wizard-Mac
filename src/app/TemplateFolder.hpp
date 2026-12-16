#pragma once
// Where the templates for new sources are (c64core/Templates.hpp): the repository's templates/
// folder the app was built from, so an edit there needs no rebuild; else the copy in the app
// bundle (Contents/Resources/templates); C64W_TEMPLATES_DIR overrides both (tests). New
// Project and New File read it; Preferences shows and resets it.

#include "c64core/Templates.hpp"

#include <QString>

namespace templatefolder {

// $C64W_TEMPLATES_DIR, else the source tree's templates/, else the bundle's Resources/templates.
QString path();
// The source for a new project's main file or a new file, from the folder when it has one.
std::string source(c64::templates::Kind kind, c64::MachineType machine, const std::string& model, const std::string& title);
// Fills the folder with the default templates: the missing ones, or all of them (reset).
bool prepare(bool reset, QString* error = nullptr);
// Makes the folder (with any missing defaults) and shows it in the Finder.
bool reveal(QString* error = nullptr);

}  // namespace templatefolder
