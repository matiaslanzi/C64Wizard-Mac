// Preferences > Keybindings: every menu command is listed, a changed shortcut works in every
// window and after a restart, a taken one leaves its old command, and keys that can't be used
// are refused. Also Build & Run on Ultimate's Shift+Cmd+R.
#include "CodeEditor.hpp"
#include "Keybindings.hpp"
#include "MainWindow.hpp"
#include "Preferences.hpp"

#include <QAction>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

#include <memory>

namespace {
const QKeySequence kShiftCmdR(Qt::CTRL | Qt::SHIFT | Qt::Key_R);
const QKeySequence kCmdJ(Qt::CTRL | Qt::Key_J);

QAction* action(MainWindow& w, const char* id) {
  return w.menuBar()->findChild<QAction*>(id) ? w.menuBar()->findChild<QAction*>(id) : w.findChild<QAction*>(id);
}
QLabel* message(PreferencesDialog& d) { return d.findChild<QLabel*>("labelKeybindingMessage"); }
void press(PreferencesDialog& d, const char* id, Qt::Key key, Qt::KeyboardModifiers m) {
  QVERIFY(d.keybindingsPage()->select(id));
  QTest::keyClick(d.findChild<QKeySequenceEdit*>("editKeybinding"), key, m);
}
}  // namespace

class KeybindingsGuiTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase() {
    QCoreApplication::setOrganizationName("C64Wizard");
    QCoreApplication::setApplicationName("C64Wizard Keybindings Tests");
  }
  void init() { QSettings().clear(); }
  void cleanupTestCase() { QSettings().clear(); }

  void everyMenuCommandIsListed() {
    MainWindow w;
    QStringList ids;
    for (const auto& c : keybindings::commands()) ids << c.id;
    // every action in the menus but the lists of files, windows, lessons and color schemes
    std::function<void(QMenu*)> walk = [&](QMenu* menu) {
      const QString n = menu->objectName();
      if (n == "menuSamples" || n == "menuOpenRecent" || n == "menuOpenProjects" || n == "menuColorScheme" ||
          n.startsWith("menuTutorial_"))
        return;
      for (QAction* a : menu->actions()) {
        if (a->isSeparator()) continue;
        if (a->menu()) walk(a->menu());
        else QVERIFY2(ids.contains(a->objectName()), qPrintable("not listed: " + a->text()));
      }
    };
    for (QAction* a : w.menuBar()->actions()) walk(a->menu());
    QCOMPARE(QSet<QString>(ids.begin(), ids.end()).size(), ids.size());
    // no two commands start with the same shortcut
    QMap<QString, QString> seen;
    for (const auto& c : keybindings::commands())
      for (const QKeySequence& k : c.defaults) {
        QVERIFY2(!seen.contains(k.toString()), qPrintable(c.id + " and " + seen.value(k.toString())));
        seen[k.toString()] = c.id;
      }
  }

  void ultimateHasShiftCmdR() {
    MainWindow w;
    QCOMPARE(w.runOnUltimateAction()->shortcuts(), QList<QKeySequence>{kShiftCmdR});
    QCOMPARE(action(w, "actionRenumber")->shortcut(), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_R));
    QCOMPARE(keybindings::label("actionBuildAndRunOnUltimate"), QString("Shift+Cmd+R"));
  }

  void changedShortcutWorksEverywhere() {
    QTemporaryDir tmp;
    MainWindow w, second;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    PreferencesDialog d(&w);
    press(d, "actionShowMinimap", Qt::Key_J, Qt::ControlModifier);
    QCOMPARE(action(w, "actionShowMinimap")->shortcut(), QKeySequence());   // not before OK
    d.accept();
    QCOMPARE(action(w, "actionShowMinimap")->shortcut(), kCmdJ);
    QCOMPARE(action(second, "actionShowMinimap")->shortcut(), kCmdJ);
    w.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&w));
    QSignalSpy spy(action(w, "actionShowMinimap"), &QAction::triggered);
    QTest::keyClick(&w, Qt::Key_J, Qt::ControlModifier);
    QCOMPARE(spy.count(), 1);
    MainWindow later;   // as after a restart
    QCOMPARE(action(later, "actionShowMinimap")->shortcut(), kCmdJ);
  }

  void cancelKeepsTheShortcuts() {
    MainWindow w;
    PreferencesDialog d(&w);
    press(d, "actionBuild", Qt::Key_J, Qt::ControlModifier);
    d.reject();
    QCOMPARE(action(w, "actionBuild")->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_B));
    PreferencesDialog again(&w);
    again.accept();   // and OK without a change stores nothing
    QVERIFY(!QSettings().allKeys().join(' ').contains("keybindings/"));
  }

  void takenShortcutMovesOver() {
    MainWindow w;
    PreferencesDialog d(&w);
    press(d, "actionBuild", Qt::Key_R, Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY2(message(d)->text().contains("Build & Run on Ultimate"), qPrintable(message(d)->text()));
    d.accept();
    QCOMPARE(action(w, "actionBuild")->shortcut(), kShiftCmdR);
    QVERIFY(w.runOnUltimateAction()->shortcuts().isEmpty());
    QVERIFY(!w.runOnUltimateAction()->toolTip().contains("()"));
    QCOMPARE(keybindings::label("actionBuildAndRunOnUltimate"), QString("Build > Build & Run on Ultimate"));
    // Use Default takes it back
    PreferencesDialog d2(&w);
    QVERIFY(d2.keybindingsPage()->select("actionBuildAndRunOnUltimate"));
    d2.findChild<QPushButton*>("buttonKeybindingDefault")->click();
    d2.accept();
    QCOMPARE(w.runOnUltimateAction()->shortcut(), kShiftCmdR);
    QVERIFY(action(w, "actionBuild")->shortcuts().isEmpty());
    // Reset All
    PreferencesDialog d3(&w);
    d3.findChild<QPushButton*>("buttonKeybindingResetAll")->click();
    d3.accept();
    QCOMPARE(action(w, "actionBuild")->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_B));
    QVERIFY(!QSettings().allKeys().join(' ').contains("keybindings/"));
  }

  void removeAndSecondShortcut() {
    MainWindow w;
    PreferencesDialog d(&w);
    QVERIFY(d.keybindingsPage()->select("actionStartDebugging"));
    d.findChild<QPushButton*>("buttonKeybindingRemove")->click();
    press(d, "actionBuild", Qt::Key_I, Qt::ControlModifier | Qt::ShiftModifier);   // one of Re-indent's two
    d.accept();
    QVERIFY(action(w, "actionStartDebugging")->shortcuts().isEmpty());
    QVERIFY(!action(w, "actionStartDebugging")->toolTip().contains("("));
    QCOMPARE(action(w, "actionBuild")->shortcut(), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I));
    QCOMPARE(action(w, "actionReindent")->shortcuts(), QList<QKeySequence>{QKeySequence(Qt::META | Qt::Key_I)});
    MainWindow later;
    QVERIFY(action(later, "actionStartDebugging")->shortcuts().isEmpty());
  }

  // the menus let go of their shortcuts while one is typed, and get them back however it ends
  void typingAShortcutSuspendsTheMenus() {
    MainWindow w;
    const QKeySequence build(Qt::CTRL | Qt::Key_B);
    for (const bool ok : {true, false}) {
      PreferencesDialog d(&w);
      d.showKeybindings();
      d.show();
      d.activateWindow();
      QVERIFY(QTest::qWaitForWindowActive(&d));
      QVERIFY(d.keybindingsPage()->select("actionSave"));
      d.findChild<QKeySequenceEdit*>("editKeybinding")->setFocus();
      QVERIFY(action(w, "actionBuild")->shortcuts().isEmpty());
      d.findChild<QLineEdit*>("editKeybindingSearch")->setFocus();
      QCOMPARE(action(w, "actionBuild")->shortcut(), build);
      d.findChild<QKeySequenceEdit*>("editKeybinding")->setFocus();
      QVERIFY(action(w, "actionBuild")->shortcuts().isEmpty());
      if (ok) d.accept();
      else d.reject();
      QCOMPARE(action(w, "actionBuild")->shortcut(), build);
    }
  }

  void unusableKeysAreRefused() {
    MainWindow w;
    PreferencesDialog d(&w);
    auto* field = d.findChild<QKeySequenceEdit*>("editKeybinding");
    const QKeySequence build(Qt::CTRL | Qt::Key_B);
    press(d, "actionBuild", Qt::Key_X, Qt::NoModifier);   // typing
    QVERIFY(message(d)->text().contains("typing"));
    QCOMPARE(field->keySequence(), build);
    press(d, "actionBuild", Qt::Key_C, Qt::ControlModifier);   // Copy's
    QVERIFY(message(d)->text().contains("Copy"));
    QCOMPARE(field->keySequence(), build);
    press(d, "actionBuild", Qt::Key_H, Qt::ControlModifier);   // macOS's Hide
    QVERIFY(message(d)->text().contains("macOS"));
    QVERIFY(d.keybindingsPage()->select("actionCopy"));
    QVERIFY(!field->isEnabled());
    d.accept();
    QCOMPARE(action(w, "actionBuild")->shortcut(), build);
  }

  void searchFindsByNameAndShortcut() {
    MainWindow w;
    PreferencesDialog d(&w);
    auto* search = d.findChild<QLineEdit*>("editKeybindingSearch");
    QTreeWidget* list = d.keybindingsPage()->list();
    auto shown = [&] {
      QStringList out;
      for (int i = 0; i < list->topLevelItemCount(); ++i)
        for (int j = 0; j < list->topLevelItem(i)->childCount(); ++j)
          if (!list->topLevelItem(i)->child(j)->isHidden()) out << list->topLevelItem(i)->child(j)->text(0);
      return out;
    };
    search->setText("ultimate");
    QVERIFY(shown().contains("Build & Run on Ultimate"));
    QVERIFY(!shown().contains("Save"));
    search->setText("Shift+Cmd+R");
    QCOMPARE(shown(), QStringList{"Build & Run on Ultimate"});
    search->clear();
    QCOMPARE(shown().size(), keybindings::commands().size());
  }

  // C64W_SCREENSHOT_DIR=... saves a picture of the page
  void screenshot() {
    const QString dir = qEnvironmentVariable("C64W_SCREENSHOT_DIR");
    if (dir.isEmpty()) QSKIP("C64W_SCREENSHOT_DIR is not set");
    MainWindow w;
    PreferencesDialog d(&w);
    d.showKeybindings();
    d.show();
    press(d, "actionBuild", Qt::Key_R, Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(d.grab().save(dir + "/keybindings.png"));
  }
};

QTEST_MAIN(KeybindingsGuiTests)
#include "test_keybindings_gui.moc"
