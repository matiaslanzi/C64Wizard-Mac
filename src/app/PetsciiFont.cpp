// PETSCII drawn with the C64 character ROM (see PetsciiFont.hpp).

#include "PetsciiFont.hpp"

#include "CharsetEditor.hpp"
#include "QtConversions.hpp"

#include <memory>
#include <optional>

namespace {
std::optional<c64::Bytes>& romOverride() {
  static std::optional<c64::Bytes> rom;
  return rom;
}
}  // namespace

PetsciiFont::PetsciiFont() {
  if (romOverride()) {
    m_rom = *romOverride();
    return;
  }
  const QString path = CharsetEditor::characterRomPath();
  if (!path.isEmpty()) readFileBytes(path, m_rom);
  if (m_rom.size() != 4096) m_rom.clear();
}

const PetsciiFont& PetsciiFont::instance() {
  static std::unique_ptr<PetsciiFont> font;
  static std::optional<c64::Bytes> loadedWith;
  if (!font || loadedWith != romOverride()) {
    font.reset(new PetsciiFont);
    loadedWith = romOverride();
  }
  return *font;
}

void PetsciiFont::overrideRom(const c64::Bytes& rom) { romOverride() = rom; }

std::uint8_t PetsciiFont::screenCode(std::uint8_t c) {
  if (c < 0x20) return static_cast<std::uint8_t>((c + 0x40) | 0x80);   // control codes: reversed letters
  if (c < 0x40) return c;
  if (c < 0x60) return static_cast<std::uint8_t>(c - 0x40);
  if (c < 0x80) return static_cast<std::uint8_t>(c - 0x20);
  if (c < 0xA0) return static_cast<std::uint8_t>((c - 0x40) | 0x80);
  if (c < 0xC0) return static_cast<std::uint8_t>(c - 0x40);
  if (c < 0xFF) return static_cast<std::uint8_t>(c - 0x80);
  return 0x5E;
}

QImage PetsciiFont::render(const c64::Bytes& petscii, QColor fg, QColor bg, bool reverse) const {
  QImage img(static_cast<int>(petscii.size()) * 8, 8, QImage::Format_RGB32);
  img.fill(bg);
  if (!isValid()) return img;
  for (std::size_t i = 0; i < petscii.size(); ++i) {
    const int code = screenCode(petscii[i]) ^ (reverse ? 0x80 : 0);
    for (int y = 0; y < 8; ++y) {
      const std::uint8_t bits = m_rom[static_cast<std::size_t>(code * 8 + y)];
      auto* line = reinterpret_cast<QRgb*>(img.scanLine(y));
      for (int x = 0; x < 8; ++x)
        if (bits & (0x80 >> x)) line[i * 8 + static_cast<std::size_t>(x)] = fg.rgb();
    }
  }
  return img;
}
