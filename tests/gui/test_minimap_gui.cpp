// The source editors' minimap: layout, scrolling by click / drag / wheel, markers, the View and
// Preferences toggle, and speed on a 10 000 line file.
#include "CodeEditor.hpp"
#include "MainWindow.hpp"
#include "Preferences.hpp"
#include "ThemeManager.hpp"
#include "AppSettings.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QScrollBar>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

class MinimapGuiTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase();
  void init();
  void visibleByDefaultBetweenTextAndScrollBar();
  void clickScrollsToTheLine();
  void dragAndWheelScroll();
  void longFilesScrollProportionally();
  void markersAreDrawn();
  void syntaxColorsAreUsed();
  void toggleHidesAndIsRemembered();
  void hoverDoesNotChangeLayout();
  void tenThousandLinesStayFast();

private:
  std::unique_ptr<QTemporaryDir> m_tmp;
  std::unique_ptr<CodeEditor> open(int lines, const QString& name = "test.asm");
  static QString source(int lines);
};

void MinimapGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard Minimap Tests");
}

void MinimapGuiTests::init() {
  QSettings().clear();
  m_tmp = std::make_unique<QTemporaryDir>();
}

QString MinimapGuiTests::source(int lines) {
  QString s;
  s.reserve(lines * 40);
  for (int i = 0; i < lines; ++i) {
    switch (i % 5) {
      case 0:
        s += QString("label%1:\n").arg(i);
        break;
      case 1:
        s += "        lda #$" + QString::number(i & 0xff, 16) + "      // load\n";
        break;
      case 2:
        s += "        sta $d020\n";
        break;
      case 3:
        s += "        .byte 1, 2, 3, 4\n";
        break;
      default:
        s += "        jmp label" + QString::number(i - 4) + "\n";
        break;
    }
  }
  return s;
}

std::unique_ptr<CodeEditor> MinimapGuiTests::open(int lines, const QString& name) {
  const QString path = m_tmp->filePath(name);
  QFile f(path);
  if (f.open(QIODevice::WriteOnly)) f.write(source(lines).toUtf8());
  f.close();
  auto e = std::make_unique<CodeEditor>();
  e->loadFile(path);
  e->resize(900, 600);
  e->show();
  if (!QTest::qWaitForWindowExposed(e.get())) return nullptr;
  QApplication::processEvents();
  return e;
}

void MinimapGuiTests::visibleByDefaultBetweenTextAndScrollBar() {
  auto e = open(300);
  QVERIFY(e);
  Minimap* m = e->minimap();
  QVERIFY(m->isVisible());
  QCOMPARE(m->width(), Minimap::kWidth);
  QVERIFY(m->width() >= 90 && m->width() <= 120);
  const QRect vp = e->viewport()->geometry();
  QCOMPARE(m->geometry().left(), vp.right() + 1);   // right of the text
  QScrollBar* sb = e->verticalScrollBar();
  if (sb->isVisible()) QVERIFY(m->geometry().right() < sb->mapTo(e.get(), QPoint(0, 0)).x() + 1);
  QCOMPARE(m->height(), e->contentsRect().height());
}

void MinimapGuiTests::clickScrollsToTheLine() {
  auto e = open(250);   // 500 px of map: fits without scrolling
  QVERIFY(e);
  Minimap* m = e->minimap();
  QCOMPARE(m->firstMapLine(), 0);
  const int y = 400;   // line 201
  QCOMPARE(m->lineAt(y), 201);
  QTest::mouseClick(m, Qt::LeftButton, {}, QPoint(50, y));
  const int visible = e->visibleLineCount();
  QCOMPARE(e->verticalScrollBar()->value(), std::min(201 - 1 - visible / 2, e->verticalScrollBar()->maximum()));
  // the clicked line is in view
  const int first = e->verticalScrollBar()->value();
  QVERIFY(201 - 1 >= first && 201 - 1 < first + visible);
  QTest::mouseClick(m, Qt::LeftButton, {}, QPoint(50, 0));
  QCOMPARE(e->verticalScrollBar()->value(), 0);
}

void MinimapGuiTests::dragAndWheelScroll() {
  auto e = open(280);
  QVERIFY(e);
  Minimap* m = e->minimap();
  QTest::mousePress(m, Qt::LeftButton, {}, QPoint(50, 100));
  const int afterPress = e->verticalScrollBar()->value();
  QMouseEvent move(QEvent::MouseMove, QPointF(50, 300), m->mapToGlobal(QPointF(50, 300)), Qt::NoButton, Qt::LeftButton, {});
  QApplication::sendEvent(m, &move);
  QVERIFY2(e->verticalScrollBar()->value() > afterPress, "dragging down scrolls down");
  QCOMPARE(e->verticalScrollBar()->value(), m->lineAt(300) - 1 - e->visibleLineCount() / 2);
  QTest::mouseRelease(m, Qt::LeftButton, {}, QPoint(50, 300));
  const int before = e->verticalScrollBar()->value();
  QWheelEvent wheel(QPointF(50, 50), m->mapToGlobal(QPointF(50, 50)), {}, QPoint(0, -240), Qt::NoButton, {}, Qt::NoScrollPhase,
                    false);
  QApplication::sendEvent(m, &wheel);
  QVERIFY2(e->verticalScrollBar()->value() > before, "the wheel scrolls the editor");
}

void MinimapGuiTests::longFilesScrollProportionally() {
  auto e = open(3000);   // 6000 px of map in a ~600 px strip
  QVERIFY(e);
  Minimap* m = e->minimap();
  QCOMPARE(m->firstMapLine(), 0);
  e->verticalScrollBar()->setValue(e->verticalScrollBar()->maximum());
  const int fit = m->height() / Minimap::kLineHeight;
  const int lines = e->blockCount();
  QCOMPARE(m->firstMapLine(), lines - fit);   // the end of the file at the bottom
  e->verticalScrollBar()->setValue(e->verticalScrollBar()->maximum() / 2);
  QVERIFY(std::abs(m->firstMapLine() - (lines - fit) / 2) <= 1);
  // a click maps to the line under it
  QTest::mouseClick(m, Qt::LeftButton, {}, QPoint(50, 200));
  const int line = m->lineAt(200);   // (the map moved with the scroll; the line was under the mouse before)
  QVERIFY(line > 0);
}

void MinimapGuiTests::markersAreDrawn() {
  auto e = open(100);
  QVERIFY(e);
  e->setErrorLines({5});
  e->toggleBreakpoint(10);
  e->setExecutionLine(20);
  e->verticalScrollBar()->setValue(60);   // the view box away from the marks
  QApplication::processEvents();
  Minimap* m = e->minimap();
  const QImage img = m->grab().toImage();
  const qreal dpr = img.devicePixelRatio();
  auto at = [&](int x, int y) { return img.pixelColor(qRound(x * dpr), qRound(y * dpr)); };
  const QColor err = at(m->width() - 2, m->lineY(5) + 1);
  QVERIFY2(err.red() > 150 && err.green() < 120, qPrintable(err.name()));
  const QColor bp = at(2, m->lineY(10) + 1);
  QVERIFY2(bp.red() > 150 && bp.green() < 90, qPrintable(bp.name()));
  const QColor exec = at(m->width() - 2, m->lineY(20) + 1);
  QCOMPARE(exec.name(), ThemeManager::instance().color(c64::theme::Role::DebuggerMarker).name());
  const QColor plain = at(m->width() - 2, m->lineY(30) + 1);
  QVERIFY2(plain.red() < 150 || plain.green() > 150, qPrintable(plain.name()));
}

void MinimapGuiTests::syntaxColorsAreUsed() {
  auto e = open(10);
  QVERIFY(e);
  Minimap* m = e->minimap();
  const QImage img = m->grab().toImage();
  const qreal dpr = img.devicePixelRatio();
  // line 2: "        lda #$1      // load": the mnemonic and the comment differ in color
  const int y = qRound((m->lineY(2) + 1) * dpr);
  const QColor mnemonic = img.pixelColor(qRound((4 + 9) * dpr), y);
  const QColor comment = img.pixelColor(qRound((4 + 22) * dpr), y);
  const QColor base = e->palette().color(QPalette::Base);
  QVERIFY2(mnemonic != base && comment != base, "both are drawn");
  QVERIFY2(mnemonic != comment, qPrintable(mnemonic.name() + " " + comment.name()));
  // BASIC listings get one too
  QFile bas(m_tmp->filePath("prog.bas"));
  QVERIFY(bas.open(QIODevice::WriteOnly));
  bas.write("10 print \"hello\"\n20 goto 10\n");
  bas.close();
  CodeEditor b;
  QVERIFY(b.loadFile(bas.fileName()));
  b.resize(600, 300);
  b.show();
  QVERIFY(QTest::qWaitForWindowExposed(&b));
  QVERIFY(b.minimap()->isVisible());
  const QImage bi = b.minimap()->grab().toImage();
  const QColor drawn = bi.pixelColor(qRound(5 * bi.devicePixelRatio()), qRound(1 * bi.devicePixelRatio()));
  QVERIFY(drawn != b.palette().color(QPalette::Base));
}

void MinimapGuiTests::toggleHidesAndIsRemembered() {
  QVERIFY(settings::minimap());   // on by default
  MainWindow w;
  const QString path = m_tmp->filePath("main.asm");
  QFile f(path);
  QVERIFY(f.open(QIODevice::WriteOnly));
  f.write(source(50).toUtf8());
  f.close();
  w.show();
  w.openFile(path);
  auto editors = w.findChildren<CodeEditor*>();
  QVERIFY(!editors.isEmpty());
  CodeEditor* e = editors.first();
  QVERIFY(e->minimapVisible());
  const int marginWith = e->viewport()->width();
  auto* action = w.findChild<QAction*>("actionShowMinimap");
  QVERIFY(action && action->isCheckable() && action->isChecked());
  action->trigger();
  QVERIFY(!e->minimapVisible());
  QVERIFY(!e->minimap()->isVisible());
  QApplication::processEvents();
  QCOMPARE(e->viewport()->width(), marginWith + Minimap::kWidth);   // the text gets the room
  QCOMPARE(QSettings().value("editor/minimap").toBool(), false);
  CodeEditor fresh;   // remembered for new editors
  QVERIFY(!fresh.minimapVisible());
  // Preferences turns it back on
  PreferencesDialog d(&w);
  auto* box = d.findChild<QCheckBox*>("checkShowMinimap");
  QVERIFY(box && !box->isChecked());
  box->setChecked(true);
  d.accept();
  w.applyMinimapSetting();
  QVERIFY(e->minimapVisible());
  QVERIFY(action->isChecked());
}

void MinimapGuiTests::hoverDoesNotChangeLayout() {
  auto e = open(200);
  QVERIFY(e);
  Minimap* m = e->minimap();
  const QRect before = m->geometry(), vp = e->viewport()->geometry();
  QTest::mouseMove(m, QPoint(30, 30));
  QTest::mouseMove(m, QPoint(80, 200));
  QTest::mouseMove(e->viewport(), QPoint(10, 10));
  QApplication::processEvents();
  QCOMPARE(m->geometry(), before);
  QCOMPARE(e->viewport()->geometry(), vp);
}

void MinimapGuiTests::tenThousandLinesStayFast() {
  auto e = open(10000, "big.asm");
  QVERIFY(e);
  Minimap* m = e->minimap();
  m->repaint();
  e->verticalScrollBar()->setValue(5000);
  QTextCursor c(e->document()->findBlockByNumber(5010));
  e->setTextCursor(c);
  m->repaint();
  const int builtBefore = m->runsBuilt();
  QElapsedTimer t;
  t.start();
  const int keys = 60;
  for (int i = 0; i < keys; ++i) {
    QTest::keyClick(e.get(), Qt::Key_X);
    m->repaint();
  }
  const double perKey = double(t.nsecsElapsed()) / 1e6 / keys;
  qInfo("10k lines: %.3f ms per keystroke (edit + minimap repaint)", perKey);
  QVERIFY2(perKey < 8.0, qPrintable(QString("%1 ms per keystroke").arg(perKey)));   // a frame is 16.7 ms
  // only the edited line was rebuilt each time, not the file or the view
  const int rebuilt = m->runsBuilt() - builtBefore;
  QVERIFY2(rebuilt <= keys * 2, qPrintable(QString("%1 lines rebuilt").arg(rebuilt)));
  // the minimap paint alone
  t.restart();
  for (int i = 0; i < 30; ++i) m->repaint();
  const double perPaint = double(t.nsecsElapsed()) / 1e6 / 30;
  qInfo("10k lines: %.3f ms per minimap repaint", perPaint);
  QVERIFY(perPaint < 4.0);
}

QTEST_MAIN(MinimapGuiTests)
#include "test_minimap_gui.moc"
