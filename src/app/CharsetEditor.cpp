// The charset editor (see CharsetEditor.hpp), and where the character ROMs come from.

#include "CharsetEditor.hpp"
#include "c64core/Machine.hpp"

#include "Preferences.hpp"

#include <QAction>
#include <QCheckBox>
#include <QSignalBlocker>
#include <QComboBox>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

struct CharsetSnapshot : GraphicsEditor::Snapshot {
  c64::CharsetProject project;
  int current = 0;
};

bool readFileBytes(const QString& path, c64::Bytes& out) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return false;
  const QByteArray b = f.readAll();
  out.assign(b.begin(), b.end());
  return true;
}

QByteArray toQByteArray(const c64::Bytes& b) {
  return QByteArray(reinterpret_cast<const char*>(b.data()), static_cast<qsizetype>(b.size()));
}

}  // namespace

namespace {
using c64::TextCharMode;
bool isVic20(TextCharMode m) { return m == TextCharMode::VIC20 || m == TextCharMode::VIC20_8x16; }
bool isDirect(TextCharMode m) {
  return m == TextCharMode::Mega65FCM || m == TextCharMode::Mega65FCM16Bit || m == TextCharMode::Mega65NCM;
}
bool hasMulticolorChars(TextCharMode m) {
  return m == TextCharMode::Multicolor || m == TextCharMode::TEDMulticolor || isVic20(m);
}
// the char color's bits: 3 on the C64 and VIC-20 in multicolor charsets; the TED keeps its
// luminance (bits 4-6) and uses bit 3 as the multicolor flag
int charColorMask(TextCharMode m) {
  if (m == TextCharMode::TEDMulticolor) return 0x77;
  if (m == TextCharMode::TEDHires) return 0x7f;
  return hasMulticolorChars(m) ? 7 : 255;
}

c64::BitmapLayout layoutFor(TextCharMode m, bool multicolor) { return gfx::charLayout(m, multicolor); }

// the modes the combo offers, in this order
// (the machines VICE emulates: C64, VIC-20, Plus/4 and C16 (TED), C128 VDC; other modes
// (MEGA65, X16) open read-only)
const TextCharMode kModes[] = {TextCharMode::Hires,         TextCharMode::Multicolor, TextCharMode::ECM,
                               TextCharMode::VIC20,         TextCharMode::VIC20_8x16, TextCharMode::TEDHires,
                               TextCharMode::TEDMulticolor, TextCharMode::TEDECM,     TextCharMode::C128VDCHires,
                               TextCharMode::CBM7x0};
}  // namespace

CharsetEditor::CharsetEditor(QWidget* parent) : GraphicsEditor(parent) {
  setObjectName("CharsetEditor");
  m_leftColumn->insertWidget(0, new QLabel(tr("Characters (click to edit):")));

  auto* exportButton = new QToolButton(this);
  exportButton->setObjectName("buttonExport");
  exportButton->setText(tr("Export…"));
  exportButton->setToolTip(tr("Export all 256 characters as Kick Assembler source, raw binary or PNG"));
  connect(exportButton, &QToolButton::clicked, this, &CharsetEditor::showExportMenu);
  m_toolbar->addWidget(exportButton);
  QAction* import = m_toolbar->addAction(tr("Import…"));
  import->setObjectName("actionImport");
  import->setToolTip(tr("Import a raw charset (8 bytes per character) at the selected character"));
  connect(import, &QAction::triggered, this, &CharsetEditor::showImport);
  auto* romButton = new QToolButton(this);
  romButton->setObjectName("buttonLoadRom");
  romButton->setText(tr("Load ROM Charset…"));
  romButton->setToolTip(
      tr("Replace all characters with the project machine's character ROM (read from VICE, "
         "© Commodore Business Machines)"));
  connect(romButton, &QToolButton::clicked, this, &CharsetEditor::showRomMenu);
  m_toolbar->addWidget(romButton);
  // mode controls sit above the colors, so the toolbar never overflows
  auto* modeRow = new QHBoxLayout;
  m_mode = new QComboBox(this);
  m_mode->setObjectName("comboMode");
  for (c64::TextCharMode mode : kModes) m_mode->addItem(tr(c64::textCharModeName(mode)), int(mode));
  m_mode->setToolTip(tr("Text mode of the whole charset: the machine, and how its pixels are stored"));
  connect(m_mode, &QComboBox::currentIndexChanged, this,
          [this](int i) { setMode(static_cast<c64::TextCharMode>(m_mode->itemData(i).toInt())); });
  modeRow->addWidget(new QLabel(tr("Mode:")));
  modeRow->addWidget(m_mode);
  m_charMulticolor = new QCheckBox(tr("Multicolor char"), this);
  m_charMulticolor->setObjectName("checkCharMulticolor");
  m_charMulticolor->setToolTip(tr("In C64 multicolor and VIC-20 modes, chars with color 8-15 are multicolor (color RAM bit 3)"));
  connect(m_charMulticolor, &QCheckBox::toggled, this, &CharsetEditor::setCharMulticolor);
  modeRow->addWidget(m_charMulticolor);
  modeRow->addStretch();
  m_rightColumn->insertLayout(0, modeRow);
  m_rightColumn->addStretch();
}

bool CharsetEditor::loadFile(const QString& path, QString* error) {
  setFilePath(QFileInfo(path).absoluteFilePath());
  if (!QFileInfo::exists(path)) {
    // a charset that is not saved yet starts from the C64's upper case set, like New File
    m_project = c64::CharsetProject::createDefault();
    m_project.name = QFileInfo(path).completeBaseName().toStdString();
    if (const c64::Bytes rom = characterRom(); rom.size() == 4096)
      c64::importRawCharset(m_project, c64::Bytes(rom.begin(), rom.begin() + 2048), 0);
  } else {
    c64::Bytes bytes;
    if (!readFileBytes(path, bytes)) {
      if (error) *error = tr("Could not read %1").arg(path);
      return false;
    }
    std::string why;
    auto p = c64::CharsetProject::parse(bytes, &why);
    if (!p) {
      if (error) *error = tr("%1 is not a charset project: %2").arg(path, QString::fromStdString(why));
      return false;
    }
    m_project = std::move(*p);
  }
  if (m_project.chars.empty()) m_project.chars.assign(256, c64::CharsetChar{c64::Bytes(8, 0), 1, 0, {}});
  if (!modeSupported())
    emit message(tr("%1 is in %2 mode, which C64Wizard can't edit (it supports only machines VICE emulates). It "
                    "opens read-only; its data is kept unchanged.")
                     .arg(QFileInfo(path).fileName(), tr(c64::textCharModeName(m_project.mode))));
  setCurrentIndexRaw(0);
  refreshAll();
  resetUndo();
  return true;
}

bool CharsetEditor::modeEditable(c64::TextCharMode mode) {
  return std::find(std::begin(kModes), std::end(kModes), mode) != std::end(kModes);
}

bool CharsetEditor::modeSupported() const { return modeEditable(m_project.mode); }

bool CharsetEditor::isMulticolorChar(int index) const {
  return hasMulticolorChars(m_project.mode) && index >= 0 && index < itemCount() &&
         (m_project.chars[static_cast<std::size_t>(index)].color & 15) >= 8;
}

bool CharsetEditor::directColor(int) const { return isDirect(m_project.mode); }

c64::Bytes CharsetEditor::itemData(int index) const {
  if (index < 0 || index >= itemCount()) return {};
  return m_project.chars[static_cast<std::size_t>(index)].data;
}

c64::BitmapLayout CharsetEditor::itemLayout(int index) const { return layoutFor(m_project.mode, isMulticolorChar(index)); }

std::shared_ptr<GraphicsEditor::Snapshot> CharsetEditor::snapshot() const {
  auto s = std::make_shared<CharsetSnapshot>();
  s->project = m_project;
  s->current = currentItem();
  return s;
}

void CharsetEditor::restore(const Snapshot& s) {
  const auto& cs = static_cast<const CharsetSnapshot&>(s);
  m_project = cs.project;
  setCurrentIndexRaw(cs.current);
}

void CharsetEditor::setItemDataRaw(int index, const c64::Bytes& data) {
  if (index < 0 || index >= itemCount()) return;
  c64::Bytes d = data;
  d.resize(std::max<std::size_t>(static_cast<std::size_t>(c64::charBytesForMode(m_project.mode)),
                                 m_project.chars[static_cast<std::size_t>(index)].data.size()),
           0);
  m_project.chars[static_cast<std::size_t>(index)].data = d;
}

int CharsetEditor::charColorSlotValue(int index) const {
  if (!isMulticolorChar(index)) return 1;
  return isVic20(m_project.mode) ? 2 : 3;   // VIC-20: 00 background, 01 border, 10 char, 11 auxiliary
}

QVector<QColor> CharsetEditor::paletteColors() const { return gfx::charPalette(m_project, m_project.mode); }

QVector<QColor> CharsetEditor::itemColors(int index) const {
  const int color = index >= 0 && index < itemCount() ? m_project.chars[static_cast<std::size_t>(index)].color : 1;
  const auto& c = m_project.colors;
  return gfx::charColors(m_project.mode, color, paletteColors(), c.background, c.multicolor1, c.multicolor2);
}

QVector<gfx::ColorSlots::Slot> CharsetEditor::slotsFor(int index) const {
  const int color = index >= 0 && index < itemCount() ? m_project.chars[static_cast<std::size_t>(index)].color : 1;
  const auto& c = m_project.colors;
  const TextCharMode m = m_project.mode;
  if (isDirect(m)) return {{tr("Background"), 0, c.background}, {tr("Color %1").arg(directPen()), directPen(), directPen()}};
  if (m == TextCharMode::X16Hires) return {{tr("Background"), 0, (color >> 4) & 15}, {tr("Foreground"), 1, color & 15}};
  if (isVic20(m)) {
    if (isMulticolorChar(index))
      return {{tr("Background"), 0, c.background},
              {tr("Border"), 1, c.multicolor1},
              {tr("Char color"), 2, color & 7},
              {tr("Auxiliary"), 3, c.multicolor2}};
    return {{tr("Background"), 0, c.background}, {tr("Char color"), 1, color & 7}};
  }
  if (isMulticolorChar(index))
    return {{tr("Background"), 0, c.background},
            {tr("Multicolor 1"), 1, c.multicolor1},
            {tr("Multicolor 2"), 2, c.multicolor2},
            {tr("Char color"), 3, color & charColorMask(m)}};
  return {{tr("Background"), 0, c.background}, {tr("Char color"), 1, color & charColorMask(m)}};
}

int CharsetEditor::maxSlotColor(int pixelValue) const {
  const TextCharMode m = m_project.mode;
  const int last = static_cast<int>(paletteColors().size()) - 1;
  if (isDirect(m)) return pixelValue == 0 ? last : std::min(last, itemLayout(currentItem()).maxValue());
  // the color RAM keeps 3 bits of color; bit 3 is the multicolor flag (the VIC-20 border has 3 bits too)
  if (hasMulticolorChars(m) && m != TextCharMode::TEDMulticolor && pixelValue == charColorSlotValue(currentItem())) return 7;
  if (isVic20(m) && isMulticolorChar(currentItem()) && pixelValue == 1) return 7;
  return last;
}

void CharsetEditor::setSlotColor(int pixelValue, int color) {
  auto& c = m_project.colors;
  const int i = currentItem();
  const TextCharMode m = m_project.mode;
  auto& ch = m_project.chars[static_cast<std::size_t>(i)];
  if (m == TextCharMode::X16Hires) {
    ch.color = pixelValue == 0 ? (ch.color & 0x0f) | ((color & 15) << 4) : (ch.color & 0xf0) | (color & 15);
    return;
  }
  const bool mc = isMulticolorChar(i);
  if (pixelValue == 0) c.background = color;
  else if (isDirect(m)) return;
  else if (mc && pixelValue == 1) c.multicolor1 = color;
  else if (mc && pixelValue == (isVic20(m) ? 3 : 2)) c.multicolor2 = color;
  else ch.color = hasMulticolorChars(m) ? (ch.color & 8) | (color & charColorMask(m)) : color & charColorMask(m);
}

QString CharsetEditor::itemName(int index) const { return tr("Char %1 ($%2)").arg(index).arg(index, 2, 16, QChar('0')); }

QString CharsetEditor::extraStatus(int index) const {
  if (!modeSupported()) return tr("%1: read-only").arg(tr(c64::textCharModeName(m_project.mode)));
  const TextCharMode m = m_project.mode;
  if (isDirect(m)) return tr("%1, pen color %2").arg(tr(c64::textCharModeName(m))).arg(directPen());
  if (!hasMulticolorChars(m)) return tr(c64::textCharModeName(m));
  return isMulticolorChar(index) ? tr("multicolor char (color %1)").arg(m_project.chars[static_cast<std::size_t>(index)].color)
                                 : tr("hires char in a multicolor charset (color < 8)");
}

QByteArray CharsetEditor::encodeItem(int index) const {
  const auto& ch = m_project.chars[static_cast<std::size_t>(index)];
  QByteArray b;
  QDataStream out(&b, QIODevice::WriteOnly);
  out << qint32(ch.color) << toQByteArray(ch.data);
  return b;
}

bool CharsetEditor::decodeItem(int index, const QByteArray& bytes) {
  QDataStream in(bytes);
  qint32 color = 0;
  QByteArray data;
  in >> color >> data;
  if (in.status() != QDataStream::Ok || data.size() < 8) return false;
  auto& ch = m_project.chars[static_cast<std::size_t>(index)];
  ch.color = color & 255;
  ch.data.assign(data.begin(), data.end());
  return true;
}

void CharsetEditor::onCurrentItemChanged() {
  {
    const QSignalBlocker block(m_mode);
    for (int k = m_mode->count() - 1; k >= 0; --k)   // a read-only mode shown before
      if (!modeEditable(static_cast<TextCharMode>(m_mode->itemData(k).toInt()))) m_mode->removeItem(k);
    if (m_mode->findData(int(m_project.mode)) < 0)
      m_mode->insertItem(0, tr(c64::textCharModeName(m_project.mode)), int(m_project.mode));
    m_mode->setCurrentIndex(m_mode->findData(int(m_project.mode)));
  }
  m_mode->setEnabled(modeSupported());
  // always enabled (a greyed box reads as missing on the dark theme); ticking it in hires
  // mode switches the charset to multicolor
  const bool canTick = modeSupported() && (hasMulticolorChars(m_project.mode) || m_project.mode == TextCharMode::Hires ||
                                           m_project.mode == TextCharMode::TEDHires);
  m_charMulticolor->setEnabled(canTick);
  const QSignalBlocker block(m_charMulticolor);
  m_charMulticolor->setChecked(isMulticolorChar(currentItem()));
}

void CharsetEditor::setMode(c64::TextCharMode mode) {
  if (mode == m_project.mode || !modeSupported() || !modeEditable(mode)) return;
  modify(tr("%1 mode").arg(tr(c64::textCharModeName(mode))), [this, mode] {
    const TextCharMode old = m_project.mode;
    const std::size_t bytes = static_cast<std::size_t>(c64::charBytesForMode(mode));
    const bool newPacked = isDirect(mode);
    for (auto& ch : m_project.chars) {
      if (layoutFor(old, false).format == layoutFor(mode, false).format) {
        ch.data.resize(std::max(bytes, ch.data.size()), 0);
        continue;
      }
      // between bit planes and palette indexes: convert the pixels
      const bool mc = hasMulticolorChars(old) && ch.color >= 8;
      const c64::BitmapLayout from = layoutFor(old, mc), to = layoutFor(mode, false);
      c64::Bytes out(bytes, 0);
      for (int y = 0; y < to.height; ++y)
        for (int x = 0; x < to.width(); ++x) {
          const int v = c64::pixels::get(ch.data, from, from.packed() ? x : x * from.width() / to.width(), y);
          int nv = 0;
          if (v != 0) nv = newPacked ? std::min(to.maxValue(), mc ? v : std::max(1, ch.color & 15)) : 1;
          c64::pixels::set(out, to, x, y, nv);
        }
      ch.data = out;
    }
    m_project.mode = mode;
    // a fresh switch to a multicolor mode: make the chars multicolor
    if (mode == TextCharMode::Multicolor || mode == TextCharMode::TEDMulticolor) {
      bool any = false;
      for (const auto& ch : m_project.chars) any |= (ch.color & 15) >= 8;
      if (!any)
        for (auto& ch : m_project.chars) ch.color = (ch.color & charColorMask(mode)) | 8;
    }
    if (mode == TextCharMode::X16Hires)   // white on the background color
      for (auto& ch : m_project.chars) ch.color = ((m_project.colors.background & 15) << 4) | (ch.color & 15);
  });
}

void CharsetEditor::setCharMulticolor(bool on) {
  const int i = currentItem();
  const TextCharMode m = m_project.mode;
  const bool hires = m == TextCharMode::Hires || m == TextCharMode::TEDHires;
  if (!modeSupported() || (!hasMulticolorChars(m) && (!hires || !on))) return;
  if (hasMulticolorChars(m) && isMulticolorChar(i) == on) return;
  modify(on ? tr("Multicolor char") : tr("Hires char"), [this, i, on, m] {
    // ticking it in hires mode switches the mode
    if (m == TextCharMode::Hires) m_project.mode = TextCharMode::Multicolor;
    if (m == TextCharMode::TEDHires) m_project.mode = TextCharMode::TEDMulticolor;
    auto& ch = m_project.chars[static_cast<std::size_t>(i)];
    ch.color = on ? (ch.color | 8) : (ch.color & charColorMask(m_project.mode));
  });
}

// ---------------------------------------------------------------------- ROM charset

// C64Wizard ships no ROMs (they are Commodore's copyright): the character ROM comes from the
// C64W_CHARGEN environment variable, the file set in Preferences > Tools, or the installed VICE.
QString CharsetEditor::characterRomPath() {
  if (const QString env = qEnvironmentVariable("C64W_CHARGEN"); !env.isEmpty()) return QFileInfo::exists(env) ? env : QString();
  if (const QString set = ToolPaths::load().characterRom; !set.isEmpty() && QFileInfo(set).size() == 4096) return set;
  return viceCharacterRomPath();
}

QString CharsetEditor::viceCharacterRomPath() {
  const QString dir = ToolPaths::load().viceDataDir();
  if (dir.isEmpty()) return {};
  for (const char* name : {"C64/chargen-901225-01.bin", "C64/chargen"})   // VICE 3.x, older VICE
    if (const QString p = QDir(dir).filePath(QString::fromLatin1(name)); QFileInfo(p).size() == 4096) return p;
  return {};
}

c64::Bytes CharsetEditor::characterRom() {
  c64::Bytes rom;
  const QString path = characterRomPath();
  if (path.isEmpty() || !readFileBytes(path, rom) || rom.size() != 4096) return {};
  return rom;
}

QString CharsetEditor::characterRomName() {
  const QString path = characterRomPath();
  if (path.isEmpty()) return tr("no C64 character ROM: install VICE, or choose the ROM file in Preferences > Tools");
  return path;
}

c64::Bytes CharsetEditor::resizeCharacters(const c64::Bytes& chars, int from, int to) {
  if (from == to) return chars;
  c64::Bytes out(static_cast<std::size_t>(256 * to), 0);
  for (int c = 0; c < 256; ++c)
    for (int row = 0; row < std::min(from, to); ++row)
      out[static_cast<std::size_t>(c * to + row)] = chars[static_cast<std::size_t>(c * from + row)];
  return out;
}

c64::Bytes CharsetEditor::machineCharacters(c64::MachineType machine, const std::string& model, bool lowercase, QString* source,
                                            int charBytes) {
  const std::string file = c64::machines::characterRomFile(machine, model);
  if (!file.empty()) {
    const QString dir = ToolPaths::load().viceDataDir();
    const auto rom = c64::machines::characterRom(machine, model, dir.toStdString(), lowercase);
    if (rom.size() == 2048 || rom.size() == 4096) {
      if (source) *source = QDir(dir).filePath(QString::fromStdString(file));
      return resizeCharacters(c64::Bytes(rom.begin(), rom.end()), static_cast<int>(rom.size() / 256), charBytes);
    }
  }
  const c64::Bytes rom = characterRom();   // the C64's (also when VICE isn't there)
  if (rom.size() != 4096) return {};
  if (source)
    *source = file.empty() ? characterRomName()
                           : tr("%1 (VICE's %2 wasn't found)").arg(characterRomName(), QString::fromStdString(file));
  return resizeCharacters(c64::Bytes(rom.begin() + (lowercase ? 2048 : 0), rom.begin() + (lowercase ? 4096 : 2048)), 8,
                          charBytes);
}

bool CharsetEditor::loadRomCharset(bool lowercase, QString* error) {
  QString source;
  const int charBytes = c64::charBytesForMode(m_project.mode);
  const c64::Bytes half = machineCharacters(machine(), machineModel(), lowercase, &source, charBytes);
  if (half.size() != static_cast<std::size_t>(256 * charBytes)) {
    if (error) *error = tr("No character ROM could be read (%1).").arg(characterRomName());
    return false;
  }
  modify(lowercase ? tr("Load lowercase charset") : tr("Load uppercase charset"),
         [this, &half] { c64::importRawCharset(m_project, half, 0); });
  emit message(tr("Loaded the %1 characters of the %2 from %3")
                   .arg(lowercase ? tr("lowercase") : tr("uppercase/graphics"),
                        QString::fromStdString(c64::machines::displayName(machine())), source));
  return true;
}

void CharsetEditor::showRomMenu() {
  QMenu menu(this);
  menu.addAction(tr("Uppercase / graphics"), this, [this] {
    QString e;
    if (!loadRomCharset(false, &e)) QMessageBox::warning(this, tr("Load ROM Charset"), e);
  });
  menu.addAction(tr("Lowercase / uppercase"), this, [this] {
    QString e;
    if (!loadRomCharset(true, &e)) QMessageBox::warning(this, tr("Load ROM Charset"), e);
  });
  menu.exec(gfx::menuPosition(sender()));
}

// ---------------------------------------------------------------------- export / import

bool CharsetEditor::exportKickAsm(const QString& path, QString* error) {
  std::string hint;
  switch (m_project.mode) {
    case c64::TextCharMode::Hires:
    case c64::TextCharMode::Multicolor:
      hint = "// Put them at a 2 KB boundary and point $d018 at them.\n";
      break;
    case c64::TextCharMode::VIC20:
    case c64::TextCharMode::VIC20_8x16:
      hint = "// Put them at a 1 KB boundary the VIC can see (e.g. $1c00) and set the low nibble of $9005.\n";
      break;
    case c64::TextCharMode::TEDHires:
    case c64::TextCharMode::TEDMulticolor:
      hint =
          "// TED: put them at a 1 KB boundary, set bits 2-7 of $ff13 to the address / 1024 and clear\n"
          "// bit 2 of $ff12 (characters from RAM). Multicolor: set bit 4 of $ff07.\n";
      break;
    case c64::TextCharMode::CBM7x0:
      hint =
          "// CBM-II 7x0: 16 bytes per character, of which the 6845 shows 14 rows. The character\n"
          "// generator is a ROM; these are for your own drawing code or a replacement ROM.\n";
      break;
    case c64::TextCharMode::C128VDCHires:
      hint =
          "// C128 VDC: copy them to the VDC's character memory (16 bytes per character, e.g. at\n"
          "// $2000 in VDC RAM) through registers 18/19 and 31.\n";
      break;
    case c64::TextCharMode::Mega65FCM:
    case c64::TextCharMode::Mega65FCM16Bit:
    case c64::TextCharMode::Mega65NCM:
      hint = "// 64 bytes per char: put them at a 64-byte boundary; screen codes are address / 64.\n";
      break;
    case c64::TextCharMode::X16Hires:
      hint = "// Copy them to VERA's tile base (e.g. $1f000) with the data port.\n";
      break;
    default:
      break;
  }
  const std::string src = "// Characters from " + QFileInfo(filePath()).fileName().toStdString() + ", exported by C64Wizard (" +
                          c64::textCharModeName(m_project.mode) + ")\n" + hint +
                          c64::charsetKickAsm(m_project, 0, itemCount(), "char");
  return writeFileBytes(path, QByteArray::fromStdString(src), error);
}

bool CharsetEditor::exportRaw(const QString& path, QString* error) {
  return writeFileBytes(path, toQByteArray(m_project.bitmapData(0, itemCount())), error);
}

bool CharsetEditor::exportPng(const QString& path, QString* error) {
  constexpr int kColumns = 16;
  const int rows = (itemCount() + kColumns - 1) / kColumns;
  const c64::BitmapLayout l = itemLayout(0);
  const int cw = l.widthBits, chh = l.height;
  QImage sheet(kColumns * cw, rows * chh, QImage::Format_ARGB32);
  sheet.fill(paletteColors().value(m_project.colors.background, Qt::black));
  QPainter p(&sheet);
  for (int i = 0; i < itemCount(); ++i) p.drawImage((i % kColumns) * cw, (i / kColumns) * chh, itemImage(i));
  p.end();
  if (!sheet.save(path, "PNG")) {
    if (error) *error = tr("Could not write %1").arg(path);
    return false;
  }
  return true;
}

int CharsetEditor::importRaw(const QString& path, QString* error) {
  c64::Bytes raw;
  if (!readFileBytes(path, raw) || raw.empty()) {
    if (error) *error = tr("Could not read %1").arg(path);
    return 0;
  }
  const int at = currentItem();
  int n = 0;
  modify(tr("Import charset"), [&] { n = c64::importRawCharset(m_project, raw, at); });
  return n;
}

QString CharsetEditor::exportTarget() const {
  if (m_project.exportFilename.empty()) return {};
  return QFileInfo(filePath()).dir().filePath(QString::fromStdString(m_project.exportFilename));
}

void CharsetEditor::writeExportTarget(const QString& path, QString* error) {
  const QString suffix = QFileInfo(path).suffix().toLower();
  if (suffix == "asm" || suffix == "s" || suffix == "inc") exportKickAsm(path, error);
  else if (suffix == "png") exportPng(path, error);
  else exportRaw(path, error);
}

void CharsetEditor::showExportMenu() {
  QMenu menu(this);
  const QString dir = QFileInfo(filePath()).absolutePath();
  const QString base = QFileInfo(filePath()).completeBaseName();
  auto run = [this, dir](const QString& title, const QString& name, const QString& filter, auto fn) {
    const QString suggested = QDir(dir).filePath(name);
    const ExportChoice choice = askExportFile(title, suggested, filter, true);
    const QString path = choice.path;
    if (path.isEmpty()) return;
    QString error;
    if (!(this->*fn)(path, &error)) {
      QMessageBox::warning(this, title, error);
      return;
    }
    emit message(tr("Exported %1 characters to %2").arg(itemCount()).arg(path));
    includeExported(choice, {path});
    if (choice.everySave && !isExportTarget(path))
      modify(tr("Set export file"),
             [this, path] { m_project.exportFilename = QFileInfo(filePath()).dir().relativeFilePath(path).toStdString(); });
    else if (!choice.everySave && path == suggested && isExportTarget(path))   // the checkbox was on
      modify(tr("Clear export file"), [this] { m_project.exportFilename.clear(); });
  };
  menu.addAction(tr("Kick Assembler source (.asm)…"), this, [=] {
    run(tr("Export as Kick Assembler source"), base + "_chars.asm", tr("Assembler source (*.asm)"),
        &CharsetEditor::exportKickAsm);
  });
  menu.addAction(tr("Raw binary (%1 bytes)…").arg(itemCount() * c64::charBytesForMode(m_project.mode)), this,
                 [=] { run(tr("Export as raw binary"), base + ".bin", tr("Binary (*.bin *.chr)"), &CharsetEditor::exportRaw); });
  menu.addAction(tr("PNG…"), this,
                 [=] { run(tr("Export as PNG"), base + ".png", tr("PNG image (*.png)"), &CharsetEditor::exportPng); });
  if (!m_project.exportFilename.empty())
    menu.addAction(tr("Stop exporting on save (%1)").arg(QString::fromStdString(m_project.exportFilename)), this,
                   [this] { modify(tr("Clear export file"), [this] { m_project.exportFilename.clear(); }); });
  menu.exec(gfx::menuPosition(sender()));
}

void CharsetEditor::showImport() {
  const QString path = QFileDialog::getOpenFileName(this, tr("Import Charset"), QFileInfo(filePath()).absolutePath(),
                                                    tr("Raw charset (*.bin *.chr *.64c *.raw);;All files (*)"));
  if (path.isEmpty()) return;
  QString error;
  const int n = importRaw(path, &error);
  if (n == 0) QMessageBox::warning(this, tr("Import Charset"), error);
  else emit message(tr("Imported %1 characters from %2").arg(n).arg(path));
}
