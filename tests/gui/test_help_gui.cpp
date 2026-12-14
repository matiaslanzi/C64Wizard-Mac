// Tests of the in-app help: every page in contents.txt is bundled and renders, links between
// pages point at pages that exist, search finds and ranks pages, the help window opens from
// the Help menu and with F1, and F1 picks the page for the editor or dock with the focus.

#include "HelpWindow.hpp"
#include "MainWindow.hpp"

#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QLineEdit>
#include <QListWidget>
#include <QRegularExpression>
#include <QSettings>
#include <QTest>
#include <QTextBrowser>
#include <QTreeWidget>

class HelpTest : public QObject {
  Q_OBJECT
private slots:
  void initTestCase() {
    QCoreApplication::setOrganizationName("C64WizardHelpTest");
    QCoreApplication::setApplicationName("C64WizardHelpTest");
    QSettings().clear();
  }

  void everyPageIsBundled() {
    help::HelpIndex index;
    QVERIFY(index.load());
    QVERIFY2(index.missing().isEmpty(), qPrintable(index.missing().join(", ")));
    QVERIFY(index.pages().size() >= 20);
    for (const char* id :
         {"index", "getting-started", "debugger", "sprite-editor", "media-manager", "shortcuts", "cpu-6510", "credits"})
      QVERIFY2(index.page(id), id);
    QCOMPARE(index.pages().first().id, QString("index"));
    for (const auto& p : index.pages()) {
      QVERIFY2(!p.title.isEmpty(), qPrintable(p.id));
      QVERIFY2(p.plainText.size() > 200, qPrintable(p.id));
    }
  }

  void linksPointAtPages() {
    help::HelpIndex index;
    QVERIFY(index.load());
    static const QRegularExpression link(R"(\]\(([^)\s]+)\))");
    for (const auto& p : index.pages()) {
      for (auto it = link.globalMatch(p.markdown); it.hasNext();) {
        const QString target = it.next().captured(1);
        if (target.startsWith("http://") || target.startsWith("https://")) continue;
        QVERIFY2(!target.contains('#'), qPrintable(p.id + ": anchor links do not work: " + target));
        QVERIFY2(target.endsWith(".md"), qPrintable(p.id + ": " + target));
        QVERIFY2(index.page(target.chopped(3)), qPrintable(p.id + " links to a missing page: " + target));
      }
    }
  }

  void everyPageIsListedInTheWelcomePage() {
    help::HelpIndex index;
    QVERIFY(index.load());
    const QString welcome = index.page("index")->markdown;
    for (const auto& p : index.pages()) {
      if (p.id == "index") continue;
      QVERIFY2(welcome.contains("(" + p.id + ".md)"), qPrintable(p.id));
    }
  }

  void searchFindsAndRanks() {
    help::HelpIndex index;
    QVERIFY(index.load());
    auto hits = index.search("watchpoint");
    QVERIFY(!hits.isEmpty());
    QCOMPARE(hits.first().id, QString("debugger"));
    QVERIFY(hits.first().snippet.contains("watchpoint", Qt::CaseInsensitive));

    hits = index.search("sprite editor");
    QVERIFY(!hits.isEmpty());
    QCOMPARE(hits.first().id, QString("sprite-editor"));   // the title match wins

    hits = index.search("koala");
    QVERIFY(!hits.isEmpty());
    QCOMPARE(hits.first().id, QString("bitmap-editor"));

    QVERIFY(index.search("xyzzy-not-in-the-help").isEmpty());
    QVERIFY(index.search("   ").isEmpty());
    // every word must match
    QVERIFY(index.search("watchpoint koala").isEmpty());
  }

  void topicsForEditorsAndDocks() {
    QCOMPARE(help::HelpIndex::topicForClass("CodeEditor"), QString("source-editor"));
    QCOMPARE(help::HelpIndex::topicForClass("BitmapEditor"), QString("bitmap-editor"));
    QCOMPARE(help::HelpIndex::topicForClass("dbg::WatchView"), QString("debugger"));
    QCOMPARE(help::HelpIndex::topicForClass("live::LiveBar"), QString("ultimate"));
    QCOMPARE(help::HelpIndex::topicForClass("QWidget"), QString());
    QCOMPARE(help::HelpIndex::topicForDock("Registers"), QString("debugger"));
    QCOMPARE(help::HelpIndex::topicForDock("ProjectExplorer"), QString("projects"));
    // every topic the app can ask for exists
    help::HelpIndex index;
    QVERIFY(index.load());
    for (const char* cls :
         {"CodeEditor", "SpriteEditor", "CharsetEditor", "CharScreenEditor", "MapEditor", "BitmapEditor", "MediaEditor",
          "RegistersView", "PreferencesDialog", "AboutDialog", "UltimatePanel", "LiveBar", "UltimatePage", "HardwareTestsPanel"})
      QVERIFY2(index.page(help::HelpIndex::topicForClass(cls)), cls);
    for (const char* dock : {"ProjectExplorer", "Problems", "Output", "Registers", "Memory", "Watches", "Breakpoints",
                             "Disassembly", "UltimateDock", "HardwareTestsDock"})
      QVERIFY2(index.page(help::HelpIndex::topicForDock(dock)), dock);
  }

  void windowShowsPagesAndSearches() {
    help::HelpWindow* w = help::HelpWindow::showHelp(nullptr, "debugger");
    QVERIFY(w);
    QCOMPARE(w->currentTopic(), QString("debugger"));
    QVERIFY(w->browser()->toPlainText().contains("Watchpoints"));
    QVERIFY(w->windowTitle().contains("debugger", Qt::CaseInsensitive));
    QVERIFY(w->contentsTree()->currentItem());
    QCOMPARE(w->contentsTree()->currentItem()->data(0, Qt::UserRole).toString(), QString("debugger"));

    // links between pages work, and back returns
    w->showTopic("index");
    QCOMPARE(w->currentTopic(), QString("index"));
    w->browser()->setSource(QUrl("media-manager.md"));
    QCOMPARE(w->currentTopic(), QString("media-manager"));
    QVERIFY(w->browser()->toPlainText().contains("sector map", Qt::CaseInsensitive));
    w->browser()->backward();
    QCOMPARE(w->currentTopic(), QString("index"));

    // an unknown topic falls back to the welcome page
    w->showTopic("no-such-page");
    QCOMPARE(w->currentTopic(), QString("index"));

    // search: results replace the contents, Return opens the first one, matches are marked
    QTest::keyClicks(w->searchField(), "koala");
    QVERIFY(w->resultsList()->isVisible() || !w->isVisible());
    QVERIFY(w->resultsList()->count() >= 1);
    QCOMPARE(w->resultsList()->item(0)->data(Qt::UserRole).toString(), QString("bitmap-editor"));
    QTest::keyClick(w->searchField(), Qt::Key_Return);
    QCOMPARE(w->currentTopic(), QString("bitmap-editor"));
    QVERIFY(!w->browser()->extraSelections().isEmpty());
    w->setSearchText("xyzzy-not-in-the-help");
    QCOMPARE(w->resultsList()->count(), 1);
    QVERIFY(!(w->resultsList()->item(0)->flags() & Qt::ItemIsEnabled));
    w->setSearchText("");
    QVERIFY(w->browser()->extraSelections().isEmpty());
    w->close();
  }

  void helpMenuAndF1() {
    MainWindow mw;
    mw.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mw));
    auto* action = mw.findChild<QAction*>("actionHelp");
    QVERIFY(action);
    QVERIFY(action->shortcuts().contains(QKeySequence(Qt::Key_F1)));

    // nothing open: the welcome page
    action->trigger();
    help::HelpWindow* w = help::HelpWindow::instance();
    QVERIFY(w);
    QVERIFY(w->isVisible());
    QCOMPARE(w->currentTopic(), QString("index"));

    // the focus in a debug dock: the debugger page
    auto* registers = mw.findChild<QDockWidget*>("Registers");
    QVERIFY(registers);
    registers->show();
    registers->raise();
    QWidget* inside = registers->widget();
    QVERIFY(inside);
    inside->setFocusPolicy(Qt::StrongFocus);
    mw.activateWindow();
    inside->setFocus();
    QCOMPARE(help::contextTopic(&mw), QString("debugger"));
    action->trigger();
    QCOMPARE(w->currentTopic(), QString("debugger"));
    w->close();
  }
};

QTEST_MAIN(HelpTest)
#include "test_help_gui.moc"
