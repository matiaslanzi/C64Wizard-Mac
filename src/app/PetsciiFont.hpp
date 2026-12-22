#pragma once
// PETSCII text in the C64's own characters, for the directory, record and byte views.

#include "c64core/BinaryIO.hpp"

#include <QColor>
#include <QImage>

// Draws PETSCII with the C64 character ROM (upper case / graphics set).
class PetsciiFont {
public:
  static const PetsciiFont& instance();
  bool isValid() const { return m_rom.size() == 4096; }
  // PETSCII bytes -> one 8x8 character each; reverse draws the inverted characters.
  QImage render(const c64::Bytes& petscii, QColor fg, QColor bg, bool reverse = false) const;
  static std::uint8_t screenCode(std::uint8_t petscii);
  // for tests: use this ROM (empty for none) instead of looking for VICE's
  static void overrideRom(const c64::Bytes& rom);
private:
  PetsciiFont();
  c64::Bytes m_rom;
};

// The colors a disk's directory is listed in: the C64's start screen.
namespace c64listing {
inline const QColor kBackground(0x35, 0x28, 0x79);   // blue (6)
inline const QColor kText(0x6C, 0x5E, 0xB5);         // light blue (14)
}  // namespace c64listing
