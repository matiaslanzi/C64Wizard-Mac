#pragma once
// Live editing on the Ultimate: a bar above the sprite, charset and bitmap editors. With "Live
// on Ultimate" on, every change (a stroke while it is drawn, undo, redo, a paste) is sent to the
// C64's memory at the address set in the bar: only the bytes that changed, a moment after the
// change (debounced), at most as often as Preferences > Ultimate's rate limit allows.
// "Upload All" sends everything; "Show on Screen" sets the VIC-II so the data is visible
// (sprite pointers, positions, colors and $D015; the charset or bitmap and its screen; the
// bank in $DD00).
//
// The data is what Kick Assembler's LoadBinary would read from the editor's raw export: sprites
// in 64-byte blocks (up to the last one that isn't empty), 256 characters of 8 bytes, a bitmap's
// 8000 bytes, its 1000 screen bytes and (multicolor) 1000 color RAM bytes at $D800.

#include <QByteArray>
#include <QList>
#include <QString>
#include <QWidget>

#include <functional>
#include <optional>
#include <vector>

class DocumentEditor;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;

namespace c64 {
struct SpriteProject;
struct CharsetProject;
struct GraphicScreenProject;
}  // namespace c64
namespace ultimate {
class Client;
}

namespace live {

enum class Kind { Sprites, Charset, Bitmap };

struct Region {
  QString name;      // "sprites", "bitmap", "screen", "color", "background"
  quint16 address = 0;
  QByteArray bytes;
};
struct Write {
  quint16 address = 0;
  QByteArray bytes;
  bool operator==(const Write&) const = default;
};

// Runs of bytes that differ between before and now (same size), as offsets; runs less than
// mergeGap bytes apart become one (fewer, longer writes).
QList<Write> diff(const QByteArray& before, const QByteArray& now, quint16 base, int mergeGap = 8);

// The memory a project needs on the C64. Sprites: the address is that of sprite 0 (64-byte
// aligned). Charset: 2K aligned. Bitmap: the bitmap (8K aligned) and its screen (1K aligned).
std::vector<Region> spriteRegions(const c64::SpriteProject& p, quint16 address);
std::vector<Region> charsetRegions(const c64::CharsetProject& p, quint16 address);
std::vector<Region> bitmapRegions(const c64::GraphicScreenProject& p, quint16 bitmap, quint16 screen);

// VIC-II (and CIA 2 bank) writes that show the data; empty with *error set when the addresses
// can't be shown (not aligned, or the bitmap and its screen in different banks).
QList<Write> showSprites(const c64::SpriteProject& p, quint16 address, QString* error);
QList<Write> showCharset(const c64::CharsetProject& p, quint16 address, QString* error);
QList<Write> showBitmap(const c64::GraphicScreenProject& p, quint16 bitmap, quint16 screen, QString* error);

// "$2000", "2000", "0x2000", "8192"? -> hex only, like the rest of the app ($ optional)
std::optional<quint16> parseAddress(const QString& text);

class LiveBar : public QWidget {
  Q_OBJECT
public:
  LiveBar(Kind kind, DocumentEditor* editor, ultimate::Client* client, std::function<bool()> allowWrites,
          QWidget* parent = nullptr);
  Kind kind() const { return m_kind; }
  std::vector<Region> regions() const;   // what the editor holds now, at the bar's addresses
  bool isLive() const;
  void setLive(bool on);
  void uploadAll();
  void showOnScreen();
  void syncNow();   // sends what changed (the debounce timer does this by itself)
  QLineEdit* addressEdit() const { return m_address; }
  QLineEdit* screenEdit() const { return m_screen; }   // bitmaps only
  QLabel* statusLabel() const { return m_status; }
  static constexpr int kDebounceMs = 120;

private:
  void send(const QList<Write>& writes, const QString& what);
  void storeAddresses();
  Kind m_kind;
  DocumentEditor* m_editor;
  ultimate::Client* m_client;
  std::function<bool()> m_allowWrites;
  QCheckBox* m_live = nullptr;
  QLineEdit* m_address = nullptr;
  QLineEdit* m_screen = nullptr;
  QLabel* m_status = nullptr;
  QTimer* m_timer = nullptr;
  std::vector<Region> m_sent;   // what the C64 holds (as last sent)
};

}  // namespace live
