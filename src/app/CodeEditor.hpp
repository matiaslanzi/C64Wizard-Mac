#pragma once
// The source editor for Kick Assembler and BASIC V2: syntax highlighting, line numbers and
// breakpoints in the gutter, the debugger's current line, error marks and the minimap.

#include <functional>

#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QSet>
#include <QSyntaxHighlighter>
#include <QTextCursor>
#include <QUrl>

#include "c64core/Theme.hpp"

// Kick Assembler syntax highlighting: mnemonics, directives (.byte, .import ...),
// preprocessor (#import ...), numbers ($ff, %1010, #10), strings, labels, comments.
class KickAssHighlighter : public QSyntaxHighlighter {
  Q_OBJECT
public:
  explicit KickAssHighlighter(QTextDocument* doc);
  void applyScheme();   // takes the colors of ThemeManager's scheme (then rehighlight())

protected:
  void highlightBlock(const QString& text) override;

private:
  struct Rule {
    QRegularExpression pattern;
    c64::theme::Role role;
    QTextCharFormat format;
  };
  QList<Rule> m_rules;
  QTextCharFormat m_comment;
};

// Commodore BASIC V2 listing (petcat text format): line numbers, keywords,
// strings, REM comments and {control code} escapes.
//
// In petcat's format a lowercase letter is an unshifted key, which the C64 shows as an
// uppercase letter, and an uppercase letter is a shifted key, a graphics character. Shown "as
// the C64 does", lowercase letters are drawn in uppercase and uppercase ones are marked as
// graphics, and only lowercase keywords count (PRINT in uppercase is not a command to petcat
// or the C64). The text itself is never changed: what is shown is what petcat reads.
class BasicHighlighter : public QSyntaxHighlighter {
  Q_OBJECT
public:
  enum class Display {
    AsTyped,     // the letters as they are in the file
    Uppercase,   // lowercase drawn in uppercase; uppercase (shifted) marked as graphics
    C64Font,     // the C64 font's upper case and graphics set draws both (CodeEditor sets it)
  };
  explicit BasicHighlighter(QTextDocument* doc);
  void applyScheme();
  void setDisplay(Display display);
  Display display() const { return m_display; }

protected:
  void highlightBlock(const QString& text) override;

private:
  Display m_display = Display::AsTyped;
  QRegularExpression m_lineNumber, m_keywords, m_lowerKeywords, m_number, m_string, m_control, m_rem, m_lowerRem;
  QTextCharFormat m_lineFmt, m_keywordFmt, m_numberFmt, m_stringFmt, m_controlFmt, m_remFmt;
};

class CodeEditor;
class FindBar;

// The minimap: the whole file in miniature on the right of a source editor (2 px per line,
// 1 px per character, in the syntax colors), the visible area as a translucent box, and marks
// for errors, breakpoints, the debugger's line and the cursor line. Click or drag to scroll,
// the wheel scrolls the editor. Long files scroll along proportionally (like VS Code).
// Each line's color runs are cached on its text block (by revision), and a paint only touches
// the lines in view, so it costs the same on a 10 000 line file as on a short one.
class Minimap : public QWidget {
  Q_OBJECT
public:
  explicit Minimap(CodeEditor* editor);
  static constexpr int kWidth = 110;
  static constexpr int kLineHeight = 2;
  QSize sizeHint() const override { return {kWidth, 0}; }
  // the first file line drawn at the top, and the y of a 1-based line (-1 if it is off the map)
  int firstMapLine() const;
  int lineY(int line) const;
  int lineAt(int y) const;   // 1-based
  int runsBuilt() const { return m_runsBuilt; }   // lines (re)computed, for tests
  static void invalidate(const QTextBlock& block);

protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void wheelEvent(QWheelEvent* event) override;

private:
  void scrollTo(int y);
  CodeEditor* m_editor;
  int m_runsBuilt = 0;
};

// Plain-text editor with line numbers, current-line highlight, error markers, and a gutter
// for breakpoints (click to toggle) and the debugger's current line.
class CodeEditor : public QPlainTextEdit {
  Q_OBJECT
public:
  explicit CodeEditor(QWidget* parent = nullptr);

  // Edit menu tools that fit this editor, added to its right-click menu
  std::function<QList<QAction*>()> contextTools;

  bool loadFile(const QString& path);
  bool saveFile();
  // Text without a file (previews): highlighted as BASIC or Kick Assembler.
  void setSourceText(const QString& text, bool basic);
  // True if the text differs from the file, even when the change bypassed the undo stack
  // (e.g. text set through accessibility), which leaves isModified() false.
  bool isDirty() const { return document()->isModified() || toPlainText() != m_savedText; }
  QString filePath() const { return m_path; }
  void setFilePath(const QString& path) { m_path = path; }   // the file was renamed on disk

  void goToLine(int line, int column = 1);
  void setErrorLines(const QList<int>& lines);   // 1-based

  // Breakpoints follow their line while text is edited above them.
  struct Breakpoint {
    int line = 0;           // 1-based
    bool enabled = true;    // disabled: drawn hollow, not set in VICE
    QString condition;      // conditional: drawn with a white plus
    int ignoreCount = 0;
    bool operator==(const Breakpoint&) const = default;
  };
  QList<Breakpoint> breakpoints() const;           // one per line, sorted
  void setBreakpoints(const QList<Breakpoint>& breakpoints);
  // Changes the properties of the breakpoint on b.line; false if there is none.
  bool setBreakpointProperties(const Breakpoint& b);
  QList<int> breakpointLines() const;              // 1-based, sorted
  void setBreakpointLines(const QList<int>& lines);
  bool toggleBreakpoint(int line);                 // returns true if a breakpoint is now set
  void setUnresolvedBreakpointLines(const QSet<int>& lines);   // drawn hollow: no code there
  void setExecutionLine(int line);                 // 0 = none
  int executionLine() const { return m_execLine; }

  int lineNumberAreaWidth() const;
  void paintLineNumbers(QPaintEvent* event);
  void lineNumberAreaClicked(const QPoint& pos);
  void lineNumberAreaHovered(int y);   // -1 = mouse left

  // The gutter widget (breakpoint margin + line numbers) and the breakpoint margin's width.
  QWidget* gutter() const { return m_lineNumbers; }
  static int breakpointMarginWidth();
  // Vertical centre of a line in gutter coordinates, -1 if it is not visible.
  int lineCenterY(int line) const;

  // The label-like word at a position ("counter", "screen.top"), empty if there is none.
  QString wordAt(const QPoint& viewportPos) const;

  // Option-click (and the right-click menu): a web address opens in the default browser, a
  // memory address ($d020, 53280) opens Commodore Navigator's memory map at it, and an opcode
  // (lda, sta; not in BASIC) opens its legal or illegal opcode table. linkAt gives
  // the page for a position, empty if there is none; openLinkAt opens it.
  QUrl linkAt(const QPoint& viewportPos) const;
  bool openLinkAt(const QPoint& viewportPos);

  // The minimap (on by default; View > Show Minimap and Preferences, stored in "editor/minimap").
  Minimap* minimap() const { return m_minimap; }
  void setMinimapVisible(bool on);
  bool minimapVisible() const { return m_minimapOn; }
  static bool minimapSetting();
  // Preferences > Editor: show BASIC listings in uppercase, as the C64 does (on by default).
  static bool basicUppercaseSetting();
  // This editor shows BASIC as the C64 does (a .bas file, with the setting on).
  bool basicUppercase() const;
  QList<int> errorLines() const { return m_errorLines; }
  int visibleLineCount() const;

  // Colors and font from ThemeManager; called on every theme change.
  void applyTheme();

  // The find bar at the top (made on first use) and the highlighted matches (start, length).
  FindBar* findBar();
  bool findBarVisible() const;
  void findBarShown(bool shown);   // the bar's visibility or height changed: re-lay out
  void setSearchMatches(const QList<QPair<int, int>>& ranges);
  const QList<QPair<int, int>>& searchMatches() const { return m_searchMatches; }
  QList<int> searchMatchLines() const;   // 1-based, sorted, unique

signals:
  void breakpointToggled(int line, bool set);
  void breakpointChanged(int line);              // enabled / condition / ignore count
  void runToCursorRequested(int line);
  void addWatchRequested(const QString& expression);
  void editBreakpointRequested(int line);

protected:
  void resizeEvent(QResizeEvent* event) override;
  void keyPressEvent(QKeyEvent* event) override;
  void contextMenuEvent(QContextMenuEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void keyReleaseEvent(QKeyEvent* event) override;
  // BASIC shown as the C64 does: a listing pasted all in uppercase is made lowercase, so it
  // stays BASIC to petcat instead of turning into graphics characters
  void insertFromMimeData(const QMimeData* source) override;

private:
  void updateLinkCursor(const QPoint& viewportPos, Qt::KeyboardModifiers modifiers);
  void updateLineNumberArea(const QRect& rect, int dy);
  void updateExtraSelections();
  void updateMargins();

  QWidget* m_lineNumbers = nullptr;
  Minimap* m_minimap = nullptr;
  FindBar* m_findBar = nullptr;
  QList<QPair<int, int>> m_searchMatches;
  mutable QList<int> m_searchLinesCache;
  mutable bool m_searchLinesDirty = true;
  int findBarHeight() const;
  bool m_minimapOn = true;
  QSyntaxHighlighter* m_highlighter = nullptr;
  QString m_path;
  QString m_savedText;
  QList<int> m_errorLines;
  struct Mark {
    QTextCursor cursor;
    bool enabled = true;
    QString condition;
    int ignoreCount = 0;
  };
  QList<Mark> m_breakpoints;
  QSet<int> m_unresolved;
  int m_execLine = 0;
  int m_hoverLine = 0;
};
