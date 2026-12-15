#pragma once

#include <optional>
#include <QColor>
#include <QFont>
#include <QList>
#include <QObject>
#include <QString>
#include <QTextCharFormat>

#include "c64core/Theme.hpp"

// The app's look: its appearance (follow macOS, light, dark, or what the editor scheme is made
// for), the editor color scheme (built in or a JSON file in the themes folder) and the editor
// font. Every editor reads its colors and font from here and redraws on changed().
//
// Settings: theme/appearance ("system", "light", "dark", "scheme"), theme/scheme ("auto" =
// Light or Dark to match the appearance, a built-in id, or "file:<name>" for themes/<name>.json),
// editor/fontFamily ("" = the scheme's font, "C64 (ROM)" or a family), editor/fontSize (points).
class ThemeManager : public QObject {
  Q_OBJECT
public:
  static ThemeManager& instance();

  enum class AppearanceMode { System, Light, Dark, Scheme };
  static constexpr const char* kC64Font = "C64 (ROM)";

  struct Entry {
    QString key;     // "light", "file:My Theme"
    QString path;    // the file, for custom schemes
    c64::theme::Scheme scheme;
    bool custom() const { return !path.isEmpty(); }
  };

  // The folder with custom schemes (C64W_THEMES_DIR overrides it, for tests).
  static QString themesDir();
  // Built-ins first, then the files in themesDir() by name. Re-reads the folder.
  QList<Entry> schemes();
  // Problems found by the last schemes() (file name: what is wrong); bad files are left out.
  QStringList loadProblems() const { return m_loadProblems; }

  QString schemeKey() const;              // as stored, "auto" by default
  void setSchemeKey(const QString& key);
  AppearanceMode appearanceMode() const;
  void setAppearanceMode(AppearanceMode mode);
  QString fontFamilySetting() const;      // "" = the scheme's font
  int fontSize() const;
  void setFont(const QString& family, int size);

  // what is in use now
  const c64::theme::Scheme& scheme() const { return m_scheme; }
  bool darkAppearance() const;
  QFont editorFont() const;
  QColor color(c64::theme::Role role) const;
  QTextCharFormat format(c64::theme::Role role) const;   // color, bold, italic

  // Colors for messages in the app's own panels (Problems, find bars), readable in light and dark.
  QColor errorText() const;
  QColor warningText() const;

  // Previews a scheme without storing it (the color editor in Preferences); clearPreview() ends it.
  void preview(const c64::theme::Scheme& scheme);
  void clearPreview();

  // Saves a custom scheme as themes/<name>.json and returns its key ("file:<name>"); empty on failure.
  QString saveCustom(const c64::theme::Scheme& scheme, QString* error = nullptr);
  bool removeCustom(const QString& key, QString* error = nullptr);
  // A name not used by any scheme yet: "name", "name 2", ...
  QString freeName(const QString& name);

  // The family name of the font made from the C64 ROM (registered on first use): its upper
  // and lower case set, and its upper case and graphics set (BASIC listings, see CodeEditor).
  static QString c64FontFamily();
  static QString c64GraphicsFontFamily();
  // With the C64 font chosen: the same font in the upper case and graphics set, for BASIC
  // listings. nullopt with another font, or without a character ROM.
  std::optional<QFont> basicC64Font() const;

  static QColor qcolor(c64::theme::Rgb c) { return QColor(c.r, c.g, c.b); }
  static c64::theme::Rgb rgb(const QColor& c) { return {std::uint8_t(c.red()), std::uint8_t(c.green()), std::uint8_t(c.blue())}; }

  // Applies the stored settings (appearance first, then the scheme); called once at startup.
  void apply();

signals:
  void changed();

private:
  ThemeManager();
  void update();
  c64::theme::Scheme resolve(const QString& key) const;
  void applyAppearance();

  c64::theme::Scheme m_scheme;
  bool m_previewing = false;
  bool m_applying = false;
  QStringList m_loadProblems;
};
