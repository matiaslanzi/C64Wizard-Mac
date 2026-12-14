// Live editing on the Ultimate (see UltimateLive.hpp).

#include "UltimateLive.hpp"

#include "BitmapEditor.hpp"
#include "CharsetEditor.hpp"
#include "DocumentEditor.hpp"
#include "SpriteEditor.hpp"
#include "UltimateClient.hpp"

#include "c64core/Bitmap.hpp"
#include "c64core/Graphics.hpp"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QTimer>

#include <memory>

namespace live {

namespace {

QByteArray q(const c64::Bytes& b) {
  return QByteArray(reinterpret_cast<const char*>(b.data()), static_cast<qsizetype>(b.size()));
}
QString hex4(quint16 a) { return QString("$%1").arg(a, 4, 16, QLatin1Char('0')); }
Write reg(quint16 address, quint8 value) { return {address, QByteArray(1, char(value))}; }
// CIA 2 port A: the VIC-II bank in bits 0-1 (inverted), the serial bus idle in the others
Write bank(quint16 address) { return reg(0xdd00, static_cast<quint8>(0x94 | (3 - (address >> 14)))); }

}  // namespace

QList<Write> diff(const QByteArray& before, const QByteArray& now, quint16 base, int mergeGap) {
  QList<Write> out;
  const qsizetype common = std::min(before.size(), now.size());
  qsizetype i = 0;
  while (i < now.size()) {
    if (i < common && before[i] == now[i]) {
      ++i;
      continue;
    }
    qsizetype j = i;
    // a run ends after mergeGap equal bytes in a row
    qsizetype same = 0;
    qsizetype k = i;
    while (k < now.size()) {
      if (k < common && before[k] == now[k]) {
        if (++same >= mergeGap) break;
      } else {
        same = 0;
        j = k;
      }
      ++k;
    }
    out.append({static_cast<quint16>(base + i), now.mid(i, j - i + 1)});
    i = j + 1;
  }
  return out;
}

std::optional<quint16> parseAddress(const QString& text) {
  QString t = text.trimmed();
  if (t.startsWith('$')) t.remove(0, 1);
  else if (t.startsWith("0x", Qt::CaseInsensitive)) t.remove(0, 2);
  bool ok = false;
  const uint v = t.toUInt(&ok, 16);
  if (!ok || t.isEmpty() || v > 0xffff) return std::nullopt;
  return static_cast<quint16>(v);
}

// ---------------------------------------------------------------- regions

std::vector<Region> spriteRegions(const c64::SpriteProject& p, quint16 address) {
  int last = 0;
  for (int i = 0; i < static_cast<int>(p.sprites.size()); ++i)
    for (auto b : p.sprites[static_cast<std::size_t>(i)].data)
      if (b) last = i;
  int count = std::min(last + 1, static_cast<int>(p.sprites.size()));
  count = std::min(count, (0x10000 - address) / 64);
  return {{"sprites", address, q(p.spriteData(0, count))}};
}

std::vector<Region> charsetRegions(const c64::CharsetProject& p, quint16 address) {
  const int count = std::min({256, static_cast<int>(p.chars.size()), (0x10000 - address) / 8});
  return {{"charset", address, q(p.bitmapData(0, count))}};
}

std::vector<Region> bitmapRegions(const c64::GraphicScreenProject& p, quint16 bitmap, quint16 screen) {
  const c64::BitmapConversion c = c64::convertToBitmap(p);
  std::vector<Region> out;
  out.push_back({"bitmap", bitmap, q(c.data.bitmap).left(0x10000 - bitmap)});
  out.push_back({"screen", screen, q(c.data.screen).left(0x10000 - screen)});
  if (c.data.multicolor) out.push_back({"color", 0xd800, q(c.data.color).left(1000)});
  out.push_back({"background", 0xd021, QByteArray(1, char(c.data.background & 15))});
  return out;
}

// ---------------------------------------------------------------- show on screen

QList<Write> showSprites(const c64::SpriteProject& p, quint16 address, QString* error) {
  if (address % 64) {
    *error = QObject::tr("Sprites must start at a multiple of 64 ($%1 isn't).").arg(address, 4, 16, QLatin1Char('0'));
    return {};
  }
  const quint16 base = address & 0xc000;
  const int n = std::min<int>(8, static_cast<int>(p.sprites.size()));
  QList<Write> w{bank(address), reg(0xd018, 0x14)};   // screen at $0400 of the bank
  QByteArray pointers;
  quint8 enable = 0, multicolor = 0, msb = 0;
  for (int i = 0; i < n; ++i) {
    pointers += char(((address & 0x3fff) / 64 + i) & 0xff);
    enable |= static_cast<quint8>(1 << i);
    const auto& s = p.sprites[static_cast<std::size_t>(i)];
    if (s.multicolor()) multicolor |= static_cast<quint8>(1 << i);
    const int x = 40 + i * 32;
    if (x > 255) msb |= static_cast<quint8>(1 << i);
    w << reg(static_cast<quint16>(0xd000 + 2 * i), static_cast<quint8>(x & 0xff))
      << reg(static_cast<quint16>(0xd001 + 2 * i), 120)
      << reg(static_cast<quint16>(0xd027 + i), static_cast<quint8>(s.color & 15));
  }
  w << Write{static_cast<quint16>(base + 0x07f8), pointers} << reg(0xd010, msb) << reg(0xd017, 0) << reg(0xd01d, 0)
    << reg(0xd01c, multicolor) << reg(0xd025, static_cast<quint8>(p.multicolor1 & 15))
    << reg(0xd026, static_cast<quint8>(p.multicolor2 & 15)) << reg(0xd015, enable);
  return w;
}

QList<Write> showCharset(const c64::CharsetProject& p, quint16 address, QString* error) {
  if (address % 0x800) {
    *error = QObject::tr("A character set must start at a multiple of $0800 ($%1 isn't).").arg(address, 4, 16, QLatin1Char('0'));
    return {};
  }
  const quint16 base = address & 0xc000;
  const quint16 charOffset = address & 0x3fff;
  const quint16 screenOffset = charOffset == 0 ? 0x0800 : 0x0400;
  const quint16 screen = base + screenOffset;
  QByteArray codes, colors;
  const bool mc = p.mode == c64::TextCharMode::Multicolor;
  for (int i = 0; i < 256; ++i) {
    codes += char(i);
    const int c = i < static_cast<int>(p.chars.size()) ? p.chars[static_cast<std::size_t>(i)].color & 7 : 1;
    colors += char(mc ? c | 8 : c);
  }
  QList<Write> w{bank(address),
                 reg(0xd018, static_cast<quint8>((screenOffset / 0x400) << 4 | (charOffset / 0x800) << 1)),
                 reg(0xd016, mc ? 0x18 : 0x08),
                 reg(0xd011, p.mode == c64::TextCharMode::ECM ? 0x5b : 0x1b),
                 reg(0xd021, static_cast<quint8>(p.colors.background & 15)),
                 reg(0xd022, static_cast<quint8>(p.colors.multicolor1 & 15)),
                 reg(0xd023, static_cast<quint8>(p.colors.multicolor2 & 15)),
                 reg(0xd024, static_cast<quint8>(p.colors.bgColor4 & 15)),
                 {screen, codes},
                 {0xd800, colors}};
  return w;
}

QList<Write> showBitmap(const c64::GraphicScreenProject& p, quint16 bitmap, quint16 screen, QString* error) {
  if (bitmap % 0x2000 || screen % 0x400) {
    *error = QObject::tr("The bitmap must start at a multiple of $2000 and its screen at a multiple of $0400.");
    return {};
  }
  if ((bitmap & 0xc000) != (screen & 0xc000)) {
    *error = QObject::tr("The bitmap and its screen must be in the same 16K bank ($%1 and $%2 aren't).")
                 .arg(bitmap, 4, 16, QLatin1Char('0'))
                 .arg(screen, 4, 16, QLatin1Char('0'));
    return {};
  }
  return {bank(bitmap), reg(0xd018, static_cast<quint8>(((screen & 0x3fff) / 0x400) << 4 | ((bitmap & 0x3fff) / 0x2000) << 3)),
          reg(0xd016, p.multicolor() ? 0x18 : 0x08), reg(0xd011, 0x3b)};
}

// ---------------------------------------------------------------- the bar

LiveBar::LiveBar(Kind kind, DocumentEditor* editor, ultimate::Client* client, std::function<bool()> allowWrites, QWidget* parent)
    : QWidget(parent), m_kind(kind), m_editor(editor), m_client(client), m_allowWrites(std::move(allowWrites)) {
  setObjectName("LiveBar");
  auto* l = new QHBoxLayout(this);
  l->setContentsMargins(6, 3, 6, 3);
  m_live = new QCheckBox(tr("Live on Ultimate"), this);
  m_live->setObjectName("checkLiveUltimate");
  m_live->setToolTip(tr("Send every change to the C64 on the Ultimate as you edit (only the bytes that changed)"));
  l->addWidget(m_live);
  QSettings st;
  const QString key = "live/" + editor->filePath();
  const QString defaultAddress = kind == Kind::Sprites ? "$2000" : kind == Kind::Charset ? "$3000" : "$2000";
  m_address = new QLineEdit(st.value(key + "/address", defaultAddress).toString(), this);
  m_address->setObjectName("editLiveAddress");
  m_address->setFixedWidth(70);
  m_address->setToolTip(kind == Kind::Sprites   ? tr("Where sprite 0 goes (a multiple of 64; sprite n follows at +64n)")
                        : kind == Kind::Charset ? tr("Where the characters go (a multiple of $0800)")
                                                : tr("Where the bitmap goes (a multiple of $2000)"));
  l->addWidget(new QLabel(kind == Kind::Bitmap ? tr("bitmap at") : tr("at"), this));
  l->addWidget(m_address);
  if (kind == Kind::Bitmap) {
    m_screen = new QLineEdit(st.value(key + "/screen", "$0400").toString(), this);
    m_screen->setObjectName("editLiveScreen");
    m_screen->setFixedWidth(70);
    m_screen->setToolTip(tr("Where the bitmap's screen (its colors) goes (a multiple of $0400, in the bitmap's bank)"));
    l->addWidget(new QLabel(tr("screen at"), this));
    l->addWidget(m_screen);
  }
  auto* upload = new QPushButton(tr("Upload All"), this);
  upload->setObjectName("buttonLiveUpload");
  upload->setToolTip(tr("Send all of it now"));
  upload->setAutoDefault(false);
  auto* show = new QPushButton(tr("Show on Screen"), this);
  show->setObjectName("buttonLiveShow");
  show->setAutoDefault(false);
  show->setToolTip(kind == Kind::Sprites   ? tr("Turn on sprites 0-7 in a row, pointing at this data, with their colors")
                   : kind == Kind::Charset ? tr("Use this character set and show all 256 characters at the top of the screen")
                                           : tr("Turn on bitmap mode with this bitmap and screen"));
  l->addWidget(upload);
  l->addWidget(show);
  m_status = new QLabel(this);
  m_status->setObjectName("labelLiveStatus");
  l->addWidget(m_status, 1);

  m_timer = new QTimer(this);
  m_timer->setInterval(kDebounceMs);
  connect(m_timer, &QTimer::timeout, this, &LiveBar::syncNow);
  connect(m_live, &QCheckBox::toggled, this, [this](bool on) {
    if (on && m_allowWrites && !m_allowWrites()) {
      const QSignalBlocker block(m_live);
      m_live->setChecked(false);
      return;
    }
    if (on) {
      uploadAll();
      m_timer->start();
    } else {
      m_timer->stop();
      m_status->setText(tr("Not live"));
    }
  });
  connect(upload, &QPushButton::clicked, this, [this] {
    if (m_allowWrites && !m_allowWrites()) return;
    uploadAll();
  });
  connect(show, &QPushButton::clicked, this, [this] {
    if (m_allowWrites && !m_allowWrites()) return;
    showOnScreen();
  });
  auto addressChanged = [this] {
    storeAddresses();
    if (isLive()) uploadAll();   // the data moves: all of it goes to the new place
  };
  connect(m_address, &QLineEdit::editingFinished, this, addressChanged);
  if (m_screen) connect(m_screen, &QLineEdit::editingFinished, this, addressChanged);
  m_status->setText(tr("Not live"));
}

bool LiveBar::isLive() const { return m_live->isChecked(); }
void LiveBar::setLive(bool on) { m_live->setChecked(on); }

void LiveBar::storeAddresses() {
  QSettings st;
  const QString key = "live/" + m_editor->filePath();
  st.setValue(key + "/address", m_address->text().trimmed());
  if (m_screen) st.setValue(key + "/screen", m_screen->text().trimmed());
}

std::vector<Region> LiveBar::regions() const {
  const auto a = parseAddress(m_address->text());
  if (!a) return {};
  switch (m_kind) {
    case Kind::Sprites:
      if (auto* e = qobject_cast<SpriteEditor*>(m_editor)) return spriteRegions(e->project(), *a);
      break;
    case Kind::Charset:
      if (auto* e = qobject_cast<CharsetEditor*>(m_editor)) return charsetRegions(e->project(), *a);
      break;
    case Kind::Bitmap: {
      const auto s = m_screen ? parseAddress(m_screen->text()) : std::nullopt;
      if (!s) return {};
      if (auto* e = qobject_cast<BitmapEditor*>(m_editor)) return bitmapRegions(e->project(), *a, *s);
      break;
    }
  }
  return {};
}

void LiveBar::send(const QList<Write>& writes, const QString& what) {
  if (writes.isEmpty()) return;
  auto left = std::make_shared<int>(static_cast<int>(writes.size()));
  auto failed = std::make_shared<bool>(false);
  qsizetype bytes = 0;
  for (const auto& w : writes) bytes += w.bytes.size();
  for (const auto& w : writes)
    m_client->writeMemory(w.address, w.bytes, [this, left, failed, what, bytes](const ultimate::Reply& r) {
      if (!r.ok && !*failed) {
        *failed = true;
        m_status->setText(r.error);
        if (isLive()) {   // stop: don't keep sending into a connection that fails
          const QSignalBlocker block(m_live);
          m_live->setChecked(false);
          m_timer->stop();
        }
      }
      if (--*left == 0 && !*failed) m_status->setText(tr("%1: %n byte(s)", nullptr, static_cast<int>(bytes)).arg(what));
    });
}

void LiveBar::uploadAll() {
  const auto now = regions();
  if (now.empty()) {
    m_status->setText(tr("Not an address: %1").arg(m_address->text()));
    return;
  }
  QList<Write> writes;
  for (const auto& r : now) writes.append({r.address, r.bytes});
  send(writes, tr("uploaded to %1").arg(hex4(now.front().address)));
  m_sent = now;
}

void LiveBar::syncNow() {
  if (!isLive() || m_client->pending() > 8) return;   // the Ultimate is behind: wait
  const auto now = regions();
  if (now.empty()) return;
  QList<Write> writes;
  for (std::size_t i = 0; i < now.size(); ++i) {
    const QByteArray before = i < m_sent.size() && m_sent[i].address == now[i].address ? m_sent[i].bytes : QByteArray();
    writes.append(diff(before, now[i].bytes, now[i].address));
  }
  m_sent = now;
  send(writes, tr("live, last change"));
}

void LiveBar::showOnScreen() {
  const auto a = parseAddress(m_address->text());
  if (!a) {
    m_status->setText(tr("Not an address: %1").arg(m_address->text()));
    return;
  }
  QString error;
  QList<Write> writes;
  if (auto* e = qobject_cast<SpriteEditor*>(m_editor)) writes = showSprites(e->project(), *a, &error);
  else if (auto* c = qobject_cast<CharsetEditor*>(m_editor)) writes = showCharset(c->project(), *a, &error);
  else if (auto* b = qobject_cast<BitmapEditor*>(m_editor)) {
    const auto s = m_screen ? parseAddress(m_screen->text()) : std::nullopt;
    if (!s) error = tr("Not an address: %1").arg(m_screen ? m_screen->text() : QString());
    else writes = showBitmap(b->project(), *a, *s, &error);
  }
  if (!error.isEmpty()) {
    m_status->setText(error);
    return;
  }
  if (!isLive()) uploadAll();   // the data must be there to be seen
  send(writes, tr("shown on screen"));
}

}  // namespace live
