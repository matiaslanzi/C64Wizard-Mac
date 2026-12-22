// Appearance, color schemes and the editor font: switching recolors open editors at once
// without touching their text, undo, selection or breakpoints; custom schemes are created,
// edited, renamed, imported, exported and deleted in Preferences > Appearance; Cancel puts
// everything back; the C64 font draws the ROM's pixels.
#include "CharsetEditor.hpp"
#include "CodeEditor.hpp"
#include "Preferences.hpp"
#include "ThemeManager.hpp"
#include "ThemesPage.hpp"

#include "c64core/Theme.hpp"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextLayout>

#include <memory>

using c64::theme::Role;

namespace {
const char* kAsm =
    "// a comment\n"
    "start:  lda #$01\n"
    "        sta $d020\n"
    "        jmp start\n";

void write(const QString& path, const QByteArray& bytes) {
  QFile f(path);
  if (f.open(QIODevice::WriteOnly)) f.write(bytes);
}
QByteArray readAll(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
// the color the highlighter gave the character at (line, column)
QColor colorAt(CodeEditor* e, int line, int column) {
  const QTextBlock b = e->document()->findBlockByNumber(line);
  for (const QTextLayout::FormatRange& r : b.layout()->formats())
    if (column >= r.start && column < r.start + r.length) return r.format.foreground().color();
  return {};
}
QColor rolor(Role r) { return ThemeManager::instance().color(r); }
}  // namespace

class ThemeGuiTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase();
  void init();
  void switchingSchemesRecolorsOpenEditors();
  void appearanceIsRequestedAndRemembered();
  void c64FontDrawsTheRomPixels();
  void customSchemeCreateEditRenameDelete();
  void importAndExport();
  void brokenFilesAreReportedNotLoaded();
  void cancelPutsEverythingBack();
  void fontChoiceIsLive();
  void screenshots();

private:
  QTemporaryDir m_dir;
  QString m_themes;
  std::unique_ptr<CodeEditor> editor();
};

void ThemeGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard Theme Tests");
  m_themes = m_dir.filePath("themes");
  qputenv("C64W_THEMES_DIR", m_themes.toUtf8());
}

void ThemeGuiTests::init() {
  QSettings().clear();
  QDir(m_themes).removeRecursively();
  ThemeManager::instance().clearPreview();
  ThemeManager::instance().setSchemeKey("auto");
  ThemeManager::instance().setAppearanceMode(ThemeManager::AppearanceMode::System);
  ThemeManager::instance().setFont({}, 13);
}

std::unique_ptr<CodeEditor> ThemeGuiTests::editor() {
  const QString path = m_dir.filePath("main.asm");
  write(path, kAsm);
  auto e = std::make_unique<CodeEditor>();
  e->resize(600, 300);
  e->loadFile(path);
  e->show();
  return e;
}

void ThemeGuiTests::switchingSchemesRecolorsOpenEditors() {
  auto e = editor();
  // an edit (undo), a selection, a breakpoint
  QTextCursor c(e->document());
  c.movePosition(QTextCursor::End);
  c.insertText("; edited\n");
  QVERIFY(e->document()->isUndoAvailable());
  QTextCursor sel(e->document());
  sel.setPosition(3);
  sel.setPosition(9, QTextCursor::KeepAnchor);
  e->setTextCursor(sel);
  e->toggleBreakpoint(3);
  const QString text = e->toPlainText();
  const bool modified = e->document()->isModified();

  for (const char* id : {"dark", "c64", "solarizedLight", "solarizedDark", "monokai", "light"}) {
    ThemeManager::instance().setSchemeKey(id);
    const c64::theme::Scheme& s = *c64::theme::builtIn(id);
    QCOMPARE(ThemeManager::instance().scheme().id, s.id);
    QCOMPARE(e->palette().color(QPalette::Base), ThemeManager::qcolor(s[Role::Background].color));
    QCOMPARE(e->palette().color(QPalette::Highlight), ThemeManager::qcolor(s[Role::Selection].color));
    QCOMPARE(colorAt(e.get(), 1, 9), ThemeManager::qcolor(s[Role::Mnemonic].color));   // lda
    QCOMPARE(colorAt(e.get(), 0, 3), ThemeManager::qcolor(s[Role::Comment].color));
    QCOMPARE(colorAt(e.get(), 1, 0), ThemeManager::qcolor(s[Role::Label].color));
    // nothing else changed
    QCOMPARE(e->toPlainText(), text);
    QVERIFY(e->document()->isUndoAvailable());
    QCOMPARE(e->document()->isModified(), modified);
    QCOMPARE(e->textCursor().selectionStart(), 3);
    QCOMPARE(e->textCursor().selectionEnd(), 9);
    QCOMPARE(e->breakpointLines(), QList<int>{3});
    // the gutter is painted in the scheme's gutter color
    const QImage g = e->gutter()->grab().toImage();
    QCOMPARE(g.pixelColor(g.width() - 2, g.height() - 2), ThemeManager::qcolor(s[Role::Gutter].color));
  }
  // the C64 scheme brings its font; the others the system's fixed font
  ThemeManager::instance().setSchemeKey("c64");
  QCOMPARE(e->font().family(), ThemeManager::c64FontFamily());
  QCOMPARE(e->font().pixelSize() % 8, 0);
  ThemeManager::instance().setSchemeKey("dark");
  QVERIFY(e->font().family() != ThemeManager::c64FontFamily());
  QCOMPARE(QSettings().value("theme/scheme").toString(), QString("dark"));
  // undo still undoes the edit, not a recoloring
  e->undo();
  QVERIFY(!e->toPlainText().contains("; edited"));
}

void ThemeGuiTests::appearanceIsRequestedAndRemembered() {
  auto& tm = ThemeManager::instance();
  tm.setAppearanceMode(ThemeManager::AppearanceMode::Dark);
  QCOMPARE(QSettings().value("theme/appearance").toString(), QString("dark"));
  QCOMPARE(tm.appearanceMode(), ThemeManager::AppearanceMode::Dark);
  if (QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Dark)
    QSKIP("this platform plugin doesn't switch appearance (offscreen); checked in the real app");
  QVERIFY(tm.darkAppearance());
  QCOMPARE(tm.scheme().id, std::string("dark"));   // "auto" follows
  tm.setAppearanceMode(ThemeManager::AppearanceMode::Light);
  QCOMPARE(tm.scheme().id, std::string("light"));
  tm.setSchemeKey("monokai");
  tm.setAppearanceMode(ThemeManager::AppearanceMode::Scheme);   // as the scheme is made for: dark
  QCOMPARE(QGuiApplication::styleHints()->colorScheme(), Qt::ColorScheme::Dark);
}

void ThemeGuiTests::c64FontDrawsTheRomPixels() {
  const c64::Bytes rom = CharsetEditor::characterRom();
  if (rom.empty()) QSKIP("no C64 character ROM (VICE is not installed)");
  const QString family = ThemeManager::c64FontFamily();
  QVERIFY2(!family.isEmpty(), "the font made from the ROM was not accepted");
  const QByteArray chargen(reinterpret_cast<const char*>(rom.data()), int(rom.size()));
  QFont f(family);
  f.setPixelSize(16);
  f.setStyleStrategy(QFont::NoAntialias);
  f.setHintingPreference(QFont::PreferNoHinting);
  const QFontMetrics fm(f);
  QCOMPARE(fm.horizontalAdvance('A'), 16);
  QCOMPARE(fm.horizontalAdvance("lda"), 48);
  for (QChar ch : QStringLiteral("Aa@0{")) {
    QImage img(16, 16, QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setFont(f);
    p.setPen(Qt::black);
    p.drawText(0, fm.ascent(), QString(ch));
    p.end();
    // compare the center of every 2x2 block with the ROM bit
    const int code = ch == 'A' ? 0x41 : ch == 'a' ? 0x01 : ch == '@' ? 0x00 : ch == '0' ? 0x30 : -1;
    if (code < 0) {   // drawn glyphs: just not empty
      int dark = 0;
      for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) dark += qGray(img.pixel(x, y)) < 128;
      QVERIFY(dark > 8);
      continue;
    }
    int wrong = 0;
    for (int row = 0; row < 8; ++row)
      for (int col = 0; col < 8; ++col) {
        const bool rom = uchar(chargen[0x800 + code * 8 + row]) & (0x80 >> col);
        const bool ink = qGray(img.pixel(col * 2 + 1, row * 2 + 1)) < 128;
        wrong += rom != ink;
      }
    QVERIFY2(wrong == 0, qPrintable(QString("%1: %2 pixels differ").arg(ch).arg(wrong)));
  }
}

void ThemeGuiTests::customSchemeCreateEditRenameDelete() {
  auto e = editor();
  PreferencesDialog dlg;
  ThemesPage* page = dlg.themesPage();
  QVERIFY(page->selectKey("dark"));
  page->findChild<QPushButton*>("buttonDuplicateScheme")->click();
  QCOMPARE(page->selectedKey(), QString("file:Dark copy"));
  QVERIFY(QFile::exists(m_themes + "/Dark copy.json"));
  // built-ins can't be edited, the copy can; the change shows at once in open editors
  QVERIFY(!page->findChild<QPushButton*>("buttonDeleteScheme")->isEnabled() == false);
  QVERIFY(page->setRoleStyle(Role::Comment, {{0x11, 0xee, 0x22}, false, true}));
  QCOMPARE(colorAt(e.get(), 0, 3), QColor(0x11, 0xee, 0x22));
  QCOMPARE(colorAt(page->asmPreview(), 0, 3), QColor(0x11, 0xee, 0x22));
  QVERIFY(page->contrastText().contains("✓"));
  // a hard-to-read color is pointed out
  QVERIFY(page->setRoleStyle(Role::Number, {{0x22, 0x22, 0x22}, false, false}));
  QVERIFY2(page->contrastText().contains("number on background"), qPrintable(page->contrastText()));
  QVERIFY(page->setRoleStyle(Role::Number, c64::theme::builtIn("dark")->styles[size_t(Role::Number)]));
  // rename
  page->askName = [](const QString&, const QString&, const QString&) { return QString("Night Shift"); };
  page->findChild<QPushButton*>("buttonRenameScheme")->click();
  QCOMPARE(page->selectedKey(), QString("file:Night Shift"));
  QVERIFY(!QFile::exists(m_themes + "/Dark copy.json"));
  dlg.accept();
  // saved with the edit and in use
  const auto saved = c64::theme::fromJson(readAll(m_themes + "/Night Shift.json").toStdString());
  QVERIFY(saved.scheme);
  QCOMPARE(saved.scheme->name, std::string("Night Shift"));
  QCOMPARE((*saved.scheme)[Role::Comment].color, (c64::theme::Rgb{0x11, 0xee, 0x22}));
  QCOMPARE(ThemeManager::instance().schemeKey(), QString("file:Night Shift"));
  QCOMPARE(rolor(Role::Comment), QColor(0x11, 0xee, 0x22));
  // delete: back to Automatic
  PreferencesDialog dlg2;
  ThemesPage* page2 = dlg2.themesPage();
  QCOMPARE(page2->selectedKey(), QString("file:Night Shift"));
  page2->askYesNo = [](const QString&) { return true; };
  page2->findChild<QPushButton*>("buttonDeleteScheme")->click();
  QVERIFY(!QFile::exists(m_themes + "/Night Shift.json"));
  QCOMPARE(page2->selectedKey(), QString("auto"));
  dlg2.accept();
  QCOMPARE(ThemeManager::instance().schemeKey(), QString("auto"));
}

void ThemeGuiTests::importAndExport() {
  PreferencesDialog dlg;
  ThemesPage* page = dlg.themesPage();
  QStringList errors;
  page->showError = [&](const QString& m) { errors << m; };
  // export a built-in
  QVERIFY(page->selectKey("monokai"));
  const QString out = m_dir.filePath("monokai-export.json");
  page->askExportFile = [&](const QString& suggested) {
    [&] { QCOMPARE(suggested, QString("Monokai")); }();
    return out;
  };
  page->findChild<QPushButton*>("buttonExportScheme")->click();
  const auto exported = c64::theme::fromJson(readAll(out).toStdString());
  QVERIFY(exported.scheme);
  QCOMPARE(exported.scheme->styles, c64::theme::builtIn("monokai")->styles);
  // import it back: a new custom scheme with a free name
  page->askImportFile = [&] { return out; };
  page->findChild<QPushButton*>("buttonImportScheme")->click();
  QCOMPARE(page->selectedKey(), QString("file:Monokai 2"));
  QCOMPARE(page->selectedScheme().styles, c64::theme::builtIn("monokai")->styles);
  QVERIFY(errors.isEmpty());
  // a file that isn't a scheme: an error, nothing added
  const QString bad = m_dir.filePath("bad.json");
  write(bad, "{\"colors\": {\"background\": \"blueish\"}}");
  page->askImportFile = [&] { return bad; };
  const int count = page->findChild<QListWidget*>("listSchemes")->count();
  page->findChild<QPushButton*>("buttonImportScheme")->click();
  QCOMPARE(errors.size(), 1);
  QVERIFY2(errors[0].contains("background"), qPrintable(errors[0]));
  QCOMPARE(page->findChild<QListWidget*>("listSchemes")->count(), count);
  dlg.reject();
}

void ThemeGuiTests::brokenFilesAreReportedNotLoaded() {
  QDir().mkpath(m_themes);
  write(m_themes + "/Broken.json", "{ not json");
  write(m_themes + "/Fine.json", QByteArray::fromStdString(c64::theme::toJson(*c64::theme::builtIn("c64"))));
  const auto list = ThemeManager::instance().schemes();
  QCOMPARE(list.size(), 7);   // 6 built in + Fine
  QCOMPARE(list.last().key, QString("file:Fine"));
  QCOMPARE(ThemeManager::instance().loadProblems().size(), 1);
  QVERIFY(ThemeManager::instance().loadProblems()[0].startsWith("Broken.json: not valid JSON"));
  // a stored key whose file is broken falls back to Automatic instead of failing
  QSettings().setValue("theme/scheme", "file:Broken");
  ThemeManager::instance().apply();
  QVERIFY(ThemeManager::instance().scheme().id == "light" || ThemeManager::instance().scheme().id == "dark");
  PreferencesDialog dlg;   // and Preferences opens, saying what's wrong
  QVERIFY(dlg.findChild<QLabel*>("labelSchemeHint")->text().contains("Broken.json"));
  dlg.reject();
}

void ThemeGuiTests::cancelPutsEverythingBack() {
  auto e = editor();
  ThemeManager::instance().setSchemeKey("solarizedLight");
  const QColor before = e->palette().color(QPalette::Base);
  PreferencesDialog dlg;
  ThemesPage* page = dlg.themesPage();
  QVERIFY(page->selectKey("monokai"));
  QCOMPARE(e->palette().color(QPalette::Base), ThemeManager::qcolor((*c64::theme::builtIn("monokai"))[Role::Background].color));
  dlg.findChild<QComboBox*>("comboEditorFont")->setCurrentIndex(1);   // C64
  QCOMPARE(e->font().family(), ThemeManager::c64FontFamily());
  dlg.reject();
  QCOMPARE(e->palette().color(QPalette::Base), before);
  QVERIFY(e->font().family() != ThemeManager::c64FontFamily());
  QCOMPARE(ThemeManager::instance().schemeKey(), QString("solarizedLight"));
}

void ThemeGuiTests::fontChoiceIsLive() {
  auto e = editor();
  PreferencesDialog dlg;
  auto* combo = dlg.findChild<QComboBox*>("comboEditorFont");
  auto* size = dlg.findChild<QSpinBox*>("spinEditorFontSize");
  combo->setCurrentIndex(combo->findData(QString(ThemeManager::kC64Font)));
  size->setValue(20);   // C64 pixels: rounds to 24
  QCOMPARE(e->font().family(), ThemeManager::c64FontFamily());
  QCOMPARE(e->font().pixelSize(), 24);
  QCOMPARE(QFontMetrics(e->font()).horizontalAdvance('x'), 24);
  // another fixed font
  int other = -1;
  for (int i = 2; i < combo->count() && other < 0; ++i) other = i;
  if (other > 0) {
    combo->setCurrentIndex(other);
    size->setValue(17);
    QCOMPARE(e->font().family(), combo->itemData(other).toString());
    QCOMPARE(e->font().pointSize(), 17);
  }
  dlg.accept();
  QCOMPARE(QSettings().value("editor/fontSize").toInt(), 17 > 0 && other > 0 ? 17 : 20);
}

void ThemeGuiTests::screenshots() {
  const QString dir = qEnvironmentVariable("C64W_SCREENSHOT_DIR");
  if (dir.isEmpty()) QSKIP("set C64W_SCREENSHOT_DIR to save screenshots");
  PreferencesDialog dlg;
  dlg.resize(1250, 720);
  dlg.showAppearance();
  dlg.show();
  for (const char* id : {"light", "dark", "c64", "solarizedLight", "solarizedDark", "monokai"}) {
    QVERIFY(dlg.themesPage()->selectKey(id));
    QApplication::processEvents();
    dlg.grab().save(QDir(dir).filePath(QString("theme-prefs-%1.png").arg(id)));
  }
  dlg.reject();
}

QTEST_MAIN(ThemeGuiTests)
#include "test_theme_gui.moc"
