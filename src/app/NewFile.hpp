#pragma once
// File > New File: the types it offers and what each new file starts with, in the mode, colors and
// characters of the project's machine.

#include "c64core/Machine.hpp"

#include <QString>

#include <string>
#include <vector>

namespace newfile {

// how a new character set starts: with the C64's own characters, or empty
enum class CharsetStart { RomUppercase, RomLowercase, Empty };

struct Type {
  QString label;      // as the dialog lists it
  QString fileName;   // the name suggested; its extension is the type
  QString filter;     // of the save dialog
  CharsetStart charset = CharsetStart::RomUppercase;
};
std::vector<Type> types();

// Writes a new file of the type its extension names (.asm for one it doesn't know).
bool create(const QString& path, c64::MachineType machine, const std::string& model, CharsetStart start,
            QString* error = nullptr);
// size bytes of one value, as typed: "$00", "255"
bool createBinary(const QString& path, int size, const QString& fill, QString* error = nullptr);

}  // namespace newfile
