// The app's appearance, color schemes and fonts (see ThemeManager.hpp).

#include "ThemeManager.hpp"

#include "c64core/C64Font.hpp"
#include "CharsetEditor.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QPalette>
#include <QRegularExpression>
#include <QSet>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>

using namespace c64::theme;

ThemeManager& ThemeManager::instance() {
  static ThemeManager* m = new ThemeManager;   // lives as long as the app
  return *m;
}

ThemeManager::ThemeManager() {
  m_scheme = resolve(schemeKey());
  // "auto" follows the appearance: macOS switching to dark recolors the editors
  connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
    if (m_applying) return;
    if (m_previewing) emit changed();   // the preview stays, the app's panels follow the system
    else update();
  });
}

QString ThemeManager::themesDir() {
  const QString env = qEnvironmentVariable("C64W_THEMES_DIR");
  if (!env.isEmpty()) return env;
  return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/" + QCoreApplication::applicationName() +
         "/themes";
}

QList<ThemeManager::Entry> ThemeManager::schemes() {
  QList<Entry> out;
  for (const auto& s : builtIns()) out.append({QString::fromStdString(s.id), QString(), s});
  m_loadProblems.clear();
  QDir dir(themesDir());
  for (const QFileInfo& fi : dir.entryInfoList({"*.json"}, QDir::Files, QDir::Name | QDir::IgnoreCase)) {
    QFile f(fi.filePath());
    if (!f.open(QIODevice::ReadOnly)) {
      m_loadProblems << tr("%1: can't be read").arg(fi.fileName());
      continue;
    }
    const QByteArray data = f.read(1 << 20);
    LoadResult r = fromJson(std::string_view(data.constData(), std::size_t(data.size())));
    if (!r.scheme) {
      m_loadProblems << QStringLiteral("%1: %2").arg(fi.fileName(), QString::fromStdString(r.error));
      continue;
    }
    for (const auto& w : r.warnings) m_loadProblems << QStringLiteral("%1: %2").arg(fi.fileName(), QString::fromStdString(w));
    r.scheme->id = fi.completeBaseName().toStdString();
    if (r.scheme->name.empty()) r.scheme->name = r.scheme->id;
    out.append({"file:" + fi.completeBaseName(), fi.filePath(), *r.scheme});
  }
  return out;
}

QString ThemeManager::schemeKey() const { return QSettings().value("theme/scheme", "auto").toString(); }

void ThemeManager::setSchemeKey(const QString& key) {
  QSettings().setValue("theme/scheme", key);
  m_previewing = false;
  update();
}

ThemeManager::AppearanceMode ThemeManager::appearanceMode() const {
  const QString v = QSettings().value("theme/appearance", "system").toString();
  if (v == "light") return AppearanceMode::Light;
  if (v == "dark") return AppearanceMode::Dark;
  if (v == "scheme") return AppearanceMode::Scheme;
  return AppearanceMode::System;
}

void ThemeManager::setAppearanceMode(AppearanceMode mode) {
  static const char* names[] = {"system", "light", "dark", "scheme"};
  QSettings().setValue("theme/appearance", names[int(mode)]);
  update();
}

QString ThemeManager::fontFamilySetting() const { return QSettings().value("editor/fontFamily").toString(); }
int ThemeManager::fontSize() const { return std::clamp(QSettings().value("editor/fontSize", 13).toInt(), 6, 72); }

void ThemeManager::setFont(const QString& family, int size) {
  QSettings s;
  s.setValue("editor/fontFamily", family);
  s.setValue("editor/fontSize", size);
  emit changed();
}

Scheme ThemeManager::resolve(const QString& key) const {
  if (key.startsWith("file:")) {
    const QString path = QDir(themesDir()).filePath(key.mid(5) + ".json");
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) {
      const QByteArray data = f.read(1 << 20);
      LoadResult r = fromJson(std::string_view(data.constData(), std::size_t(data.size())));
      if (r.scheme) {
        r.scheme->id = key.mid(5).toStdString();
        if (r.scheme->name.empty()) r.scheme->name = r.scheme->id;
        return *r.scheme;
      }
    }
    // a missing or broken file: as "auto"
  } else if (key != "auto") {
    if (const Scheme* s = builtIn(key.toStdString())) return *s;
  }
  return *builtIn(darkAppearance() ? "dark" : "light");
}

bool ThemeManager::darkAppearance() const {
  const Qt::ColorScheme cs = QGuiApplication::styleHints()->colorScheme();
  if (cs == Qt::ColorScheme::Dark) return true;
  if (cs == Qt::ColorScheme::Light) return false;
  if (!qApp) return false;
  return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}

void ThemeManager::applyAppearance() {
  AppearanceMode mode = appearanceMode();
  Qt::ColorScheme want = Qt::ColorScheme::Unknown;
  if (mode == AppearanceMode::Light) want = Qt::ColorScheme::Light;
  else if (mode == AppearanceMode::Dark) want = Qt::ColorScheme::Dark;
  else if (mode == AppearanceMode::Scheme) {
    const QString key = schemeKey();
    if (m_previewing) {
      want = m_scheme.appearance == Appearance::Dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light;
    } else if (key != "auto") {
      const Scheme s = resolve(key);
      want = s.appearance == Appearance::Dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light;
    }
  }
  auto* hints = QGuiApplication::styleHints();
  m_applying = true;   // our own change: colorSchemeChanged must not start another update
  if (want == Qt::ColorScheme::Unknown) hints->unsetColorScheme();
  else hints->setColorScheme(want);
  m_applying = false;
}

void ThemeManager::apply() { update(); }

void ThemeManager::update() {
  applyAppearance();
  if (!m_previewing) m_scheme = resolve(schemeKey());
  emit changed();
}

void ThemeManager::preview(const Scheme& scheme) {
  m_previewing = true;
  m_scheme = scheme;
  applyAppearance();
  emit changed();
}

void ThemeManager::clearPreview() {
  if (!m_previewing) return;
  m_previewing = false;
  update();
}

QColor ThemeManager::color(Role role) const { return qcolor(m_scheme[role].color); }

QTextCharFormat ThemeManager::format(Role role) const {
  QTextCharFormat f;
  const Style& s = m_scheme[role];
  f.setForeground(qcolor(s.color));
  if (s.bold) f.setFontWeight(QFont::Bold);
  f.setFontItalic(s.italic);
  return f;
}

QColor ThemeManager::errorText() const { return darkAppearance() ? QColor(0xff, 0x6b, 0x6b) : QColor(0xc0, 0x1c, 0x1c); }
QColor ThemeManager::warningText() const { return darkAppearance() ? QColor(0xf0, 0xb4, 0x3c) : QColor(0x9a, 0x5b, 0x00); }

namespace {
// Registers a font made from the C64 character ROM; its family name, empty without a ROM.
QString registerC64Font(const std::string& family, c64::font::CharacterSet set) {
  const std::vector<std::uint8_t> chargen = CharsetEditor::characterRom();   // VICE's, or the file set in Preferences
  if (chargen.size() != 4096) return QString();
  const auto ttf = c64::font::trueType(chargen, family, set);
  const int id =
      QFontDatabase::addApplicationFontFromData(QByteArray(reinterpret_cast<const char*>(ttf.data()), qsizetype(ttf.size())));
  const QStringList families = id < 0 ? QStringList() : QFontDatabase::applicationFontFamilies(id);
  return families.isEmpty() ? QString() : families.first();
}
}  // namespace

QString ThemeManager::c64FontFamily() {
  static QString family = registerC64Font("C64 ROM", c64::font::CharacterSet::UpperLower);
  return family;
}

QString ThemeManager::c64GraphicsFontFamily() {
  static QString family = registerC64Font("C64 ROM Graphics", c64::font::CharacterSet::UpperGraphics);
  return family;
}

std::optional<QFont> ThemeManager::basicC64Font() const {
  QFont f = editorFont();
  if (c64FontFamily().isEmpty() || f.family() != c64FontFamily() || c64GraphicsFontFamily().isEmpty()) return std::nullopt;
  f.setFamily(c64GraphicsFontFamily());   // same size and rendering, the power-on character set
  return f;
}

QFont ThemeManager::editorFont() const {
  QString family = fontFamilySetting();
  if (family.isEmpty()) family = QString::fromStdString(m_scheme.font);
  const int size = fontSize();
  if (family == kC64Font) {
    const QString c64 = c64FontFamily();
    if (!c64.isEmpty()) {
      QFont f(c64);
      // whole C64 pixels: 8, 16, 24 ... screen pixels per character
      f.setPixelSize(std::max(8, (size + 4) / 8 * 8));
      f.setStyleStrategy(QFont::NoAntialias);
      f.setHintingPreference(QFont::PreferNoHinting);
      f.setKerning(false);
      return f;
    }
    family.clear();
  }
  QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
  if (!family.isEmpty()) f.setFamily(family);
  f.setPointSize(size);
  f.setStyleHint(QFont::Monospace);
  return f;
}

QString ThemeManager::freeName(const QString& name) {
  QSet<QString> used;
  for (const Entry& e : schemes()) {
    used.insert(QString::fromStdString(e.scheme.name).toLower());
    used.insert(QString::fromStdString(e.scheme.id).toLower());
  }
  if (!used.contains(name.toLower())) return name;
  for (int i = 2;; ++i) {
    const QString n = QStringLiteral("%1 %2").arg(name).arg(i);
    if (!used.contains(n.toLower())) return n;
  }
}

QString ThemeManager::saveCustom(const Scheme& scheme, QString* error) {
  QString base = QString::fromStdString(scheme.id.empty() ? scheme.name : scheme.id);
  // a file name macOS and the JSON key both take
  base.replace(QRegularExpression(R"([/\\:*?"<>|])"), "-");
  base = base.trimmed();
  if (base.isEmpty() || base.startsWith('.')) base = "Scheme";
  if (!QDir().mkpath(themesDir())) {
    if (error) *error = tr("Can't create the folder %1").arg(themesDir());
    return {};
  }
  QSaveFile f(QDir(themesDir()).filePath(base + ".json"));
  if (!f.open(QIODevice::WriteOnly)) {
    if (error) *error = f.errorString();
    return {};
  }
  Scheme s = scheme;
  s.builtIn = false;
  f.write(QByteArray::fromStdString(toJson(s)));
  if (!f.commit()) {
    if (error) *error = f.errorString();
    return {};
  }
  return "file:" + base;
}

bool ThemeManager::removeCustom(const QString& key, QString* error) {
  if (!key.startsWith("file:")) {
    if (error) *error = tr("Built-in schemes can't be deleted");
    return false;
  }
  const QString path = QDir(themesDir()).filePath(key.mid(5) + ".json");
  // to the Trash, so a deleted scheme can be got back (test folders are just emptied)
  const bool trash = qEnvironmentVariableIsEmpty("C64W_THEMES_DIR");
  if (!(trash && QFile::moveToTrash(path)) && !QFile::remove(path)) {
    if (error) *error = tr("Can't delete %1").arg(path);
    return false;
  }
  if (schemeKey() == key) setSchemeKey("auto");
  return true;
}
