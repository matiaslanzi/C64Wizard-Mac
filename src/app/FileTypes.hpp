#pragma once
// The file types C64Wizard knows, by extension: which editor opens a file, what kind of project
// element it becomes, and the filters of the file dialogs. Every list of extensions is here.

#include <QString>
#include <QStringList>

namespace filetypes {

// The extension in lower case, without the dot.
QString suffixOf(const QString& path);

bool isAssembler(const QString& path);         // a source Kick Assembler builds: .asm .s .inc .a
bool isAssemblerExport(const QString& path);   // an export written as source, not as raw bytes
bool isBasic(const QString& path);             // .bas
bool isText(const QString& path);              // opens in the source editor; other files in the byte editor
bool isSearchable(const QString& path);        // Find in Project looks in it
bool isGraphics(const QString& path);          // .spriteproject .charsetproject .charscreen .mapproject .graphicscreen
bool isDiskOrTape(const QString& path);        // .d64 .g64 .d71 .d81 .t64 .tap
bool isTape(const QString& path);              // .t64 .tap
bool isProject(const QString& path);           // .c64proj, or a .c64 project to import
bool isForeignProject(const QString& path);    // .c64

// "<folder>/<name>.c64proj"
QString projectFileIn(const QString& folder, const QString& name);

// ---- file dialog filters
QString projectFilter();          // .c64proj
QString foreignProjectFilter();   // .c64
QString openProjectFilter();      // both
QString sourcesFilter();          // everything with an editor, or all files
QString assemblerFilter();        // .asm

}  // namespace filetypes
