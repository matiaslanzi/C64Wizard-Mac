// The source editor (see CodeEditor.hpp): highlighting, the gutter, the minimap.

#include "CodeEditor.hpp"
#include "Branding.hpp"
#include "c64core/SourceLinks.hpp"

#include "EditTools.hpp"
#include "FindBar.hpp"
#include "Keybindings.hpp"
#include "ThemeManager.hpp"
#include <QCoreApplication>
#include <QWheelEvent>
#include <QTextLayout>
#include <QAbstractTextDocumentLayout>
#include <QSettings>
#include <QScrollBar>

#include <QContextMenuEvent>
#include <QFile>
#include <QHash>
#include <QMap>
#include <QMenu>
#include <QMimeData>
#include <algorithm>
#include <optional>
#include <QMouseEvent>
#include <QPainterPath>
#include <QFontDatabase>
#include <QPainter>
#include <QSaveFile>
#include <QTextBlock>
#include <QTextStream>

// ------------------------------------------------------------------ highlighter

KickAssHighlighter::KickAssHighlighter(QTextDocument* doc) : QSyntaxHighlighter(doc) {
  using R = c64::theme::Role;
  const QString mnemonics =
      "adc|and|asl|bcc|bcs|beq|bit|bmi|bne|bpl|brk|bvc|bvs|clc|cld|cli|clv|cmp|cpx|cpy|"
      "dec|dex|dey|eor|inc|inx|iny|jmp|jsr|lda|ldx|ldy|lsr|nop|ora|pha|php|pla|plp|rol|"
      "ror|rti|rts|sbc|sec|sed|sei|sta|stx|sty|tax|tay|tsx|txa|txs|tya";
  const QString illegal = "slo|rla|sre|rra|sax|lax|dcp|isc|anc|alr|arr|sbx|sha|shx|shy|tas|las|jam";
  const QString suffix = "(\\.(z|zp|a|abs|i|im|imm))?\\b";
  m_rules.push_back(
      {QRegularExpression("\\b(" + mnemonics + ")" + suffix, QRegularExpression::CaseInsensitiveOption), R::Mnemonic, {}});
  m_rules.push_back(
      {QRegularExpression("\\b(" + illegal + ")" + suffix, QRegularExpression::CaseInsensitiveOption), R::Illegal, {}});
  m_rules.push_back({QRegularExpression("(?<![\\w])\\.[A-Za-z_]\\w*"), R::Directive, {}});
  m_rules.push_back({QRegularExpression("^\\s*#\\w+"), R::Preprocessor, {}});
  m_rules.push_back({QRegularExpression("\\b[A-Za-z_]\\w*\\s*(?=\\()"), R::Function, {}});
  m_rules.push_back({QRegularExpression("(#?\\$[0-9A-Fa-f]+|#?%[01]+|#?\\b\\d+(\\.\\d+)?\\b)"), R::Number, {}});
  m_rules.push_back({QRegularExpression("^\\s*!?[A-Za-z_]\\w*[+-]?:"), R::Label, {}});
  m_rules.push_back({QRegularExpression("\"([^\"\\\\]|\\\\.)*\""), R::String, {}});
  applyScheme();
}

void KickAssHighlighter::applyScheme() {
  const ThemeManager& t = ThemeManager::instance();
  for (auto& rule : m_rules) rule.format = t.format(rule.role);
  m_comment = t.format(c64::theme::Role::Comment);
}

void KickAssHighlighter::highlightBlock(const QString& text) {
  for (const auto& rule : m_rules) {
    auto it = rule.pattern.globalMatch(text);
    while (it.hasNext()) {
      const auto m = it.next();
      setFormat(static_cast<int>(m.capturedStart()), static_cast<int>(m.capturedLength()), rule.format);
    }
  }

  // comments: // to end of line, /* ... */ across lines (outside strings)
  setCurrentBlockState(0);
  int i = 0;
  bool inString = false;
  int blockStart = previousBlockState() == 1 ? 0 : -1;
  const int n = static_cast<int>(text.size());
  while (i < n) {
    if (blockStart >= 0) {
      const int end = static_cast<int>(text.indexOf("*/", i));
      if (end < 0) {
        setFormat(blockStart, n - blockStart, m_comment);
        setCurrentBlockState(1);
        return;
      }
      setFormat(blockStart, end + 2 - blockStart, m_comment);
      i = end + 2;
      blockStart = -1;
      continue;
    }
    const QChar c = text[i];
    if (c == '"') inString = !inString;
    if (!inString && c == '/' && i + 1 < n) {
      if (text[i + 1] == '/') {
        setFormat(i, n - i, m_comment);
        return;
      }
      if (text[i + 1] == '*') {
        blockStart = i;
        i += 2;
        continue;
      }
    }
    ++i;
  }
}

BasicHighlighter::BasicHighlighter(QTextDocument* doc) : QSyntaxHighlighter(doc) {
  const QString kw =
      "end|for|next|data|input#|input|dim|read|let|goto|run|if|restore|gosub|return|rem|stop|on|wait|"
      "load|save|verify|def|poke|print#|print|cont|list|clr|cmd|sys|open|close|get#|get|new|tab\\(|to|fn|"
      "spc\\(|then|not|step|and|or|sgn|int|abs|usr|fre|pos|sqr|rnd|log|exp|cos|sin|tan|atn|peek|len|"
      "str\\$|val|asc|chr\\$|left\\$|right\\$|mid\\$|go";
  m_lineNumber = QRegularExpression("^\\s*\\d+");
  // BASIC V2 needs no spaces between keywords, so no word boundaries here
  m_keywords = QRegularExpression("(" + kw + ")", QRegularExpression::CaseInsensitiveOption);
  m_lowerKeywords = QRegularExpression("(" + kw + ")");   // as the C64 sees them: unshifted only
  m_number = QRegularExpression("\\b\\d+(\\.\\d+)?\\b|\\$[0-9a-fA-F]+");
  m_string = QRegularExpression("\"[^\"]*(\"|$)");
  m_control = QRegularExpression("\\{[^}]*\\}");
  m_rem = QRegularExpression("rem.*$", QRegularExpression::CaseInsensitiveOption);
  m_lowerRem = QRegularExpression("rem.*$");
  applyScheme();
}

void BasicHighlighter::setDisplay(Display display) {
  if (m_display == display) return;
  m_display = display;
  rehighlight();
}

void BasicHighlighter::applyScheme() {
  using R = c64::theme::Role;
  const ThemeManager& t = ThemeManager::instance();
  m_lineFmt = t.format(R::BasicLineNumber);
  m_keywordFmt = t.format(R::BasicKeyword);
  m_numberFmt = t.format(R::Number);
  m_stringFmt = t.format(R::String);
  m_controlFmt = t.format(R::ControlCode);
  m_remFmt = t.format(R::Comment);
}

void BasicHighlighter::highlightBlock(const QString& text) {
  // mask strings so keywords inside them are not colored
  QString masked = text;
  for (auto it = m_string.globalMatch(text); it.hasNext();) {
    const auto m = it.next();
    for (qsizetype i = m.capturedStart(); i < m.capturedEnd(); ++i) masked[i] = ' ';
  }
  auto apply = [&](const QRegularExpression& re, const QTextCharFormat& f, const QString& on) {
    for (auto it = re.globalMatch(on); it.hasNext();) {
      const auto m = it.next();
      setFormat(static_cast<int>(m.capturedStart()), static_cast<int>(m.capturedLength()), f);
    }
  };
  const bool asC64 = m_display != Display::AsTyped;
  apply(m_number, m_numberFmt, masked);
  apply(asC64 ? m_lowerKeywords : m_keywords, m_keywordFmt, masked);
  apply(m_lineNumber, m_lineFmt, masked);
  apply(m_string, m_stringFmt, text);
  apply(m_control, m_controlFmt, text);
  const auto rem = (asC64 ? m_lowerRem : m_rem).match(masked);
  if (rem.hasMatch())
    setFormat(static_cast<int>(rem.capturedStart()), static_cast<int>(text.size() - rem.capturedStart()), m_remFmt);
  if (m_display != Display::Uppercase) return;

  // Uppercase: the letters outside {control codes}, as the C64's power-on character set shows
  // them. Only the drawing changes; the characters stay as they are.
  QList<bool> inCode(text.size(), false);
  for (auto it = m_control.globalMatch(text); it.hasNext();) {
    const auto m = it.next();
    for (qsizetype i = m.capturedStart(); i < m.capturedEnd(); ++i) inCode[i] = true;
  }
  for (int i = 0; i < text.size(); ++i) {
    const QChar c = text[i];
    if (inCode[i] || c.unicode() > 127 || !c.isLetter()) continue;
    QTextCharFormat f = format(i);
    if (c.isLower()) {
      f.setFontCapitalization(QFont::AllUppercase);
    } else {   // a shifted key: a graphics character on the C64
      f.setForeground(m_controlFmt.foreground());
      f.setUnderlineStyle(QTextCharFormat::DotLine);
    }
    setFormat(i, 1, f);
  }
}

// ------------------------------------------------------------------ minimap

namespace {
// one line of the minimap: runs of non-blank characters in one color
struct MapRun {
  short x, len;
  QRgb color;
};
struct MapLine : QTextBlockUserData {
  int revision = -1;
  std::vector<MapRun> runs;
};

void buildRuns(const QTextBlock& block, QRgb plain, MapLine& out) {
  out.runs.clear();
  const QString text = block.text();
  // color of each character from the highlighter's formats (the layout's)
  std::vector<QRgb> colors(static_cast<std::size_t>(text.size()), plain);
  if (const QTextLayout* layout = block.layout()) {
    for (const QTextLayout::FormatRange& r : layout->formats()) {
      if (!r.format.hasProperty(QTextFormat::ForegroundBrush)) continue;
      const QRgb c = r.format.foreground().color().rgb();
      for (int i = std::max(0, r.start); i < std::min<int>(text.size(), r.start + r.length); ++i) colors[std::size_t(i)] = c;
    }
  }
  int col = 0;
  for (int i = 0; i < text.size() && col < Minimap::kWidth; ++i) {
    const QChar ch = text.at(i);
    if (ch == '\t') {
      col = (col / 4 + 1) * 4;
      continue;
    }
    if (!ch.isSpace()) {
      const QRgb c = colors[std::size_t(i)];
      if (!out.runs.empty() && out.runs.back().color == c && out.runs.back().x + out.runs.back().len == col)
        ++out.runs.back().len;
      else out.runs.push_back({short(col), 1, c});
    }
    ++col;
  }
  out.revision = block.revision();
}
}  // namespace

Minimap::Minimap(CodeEditor* editor) : QWidget(editor), m_editor(editor) {
  setObjectName("Minimap");
  setCursor(Qt::ArrowCursor);
  setToolTip(tr("Click or drag to scroll"));
  setAttribute(Qt::WA_OpaquePaintEvent);
}

void Minimap::invalidate(const QTextBlock& block) {
  if (auto* data = static_cast<MapLine*>(block.userData())) data->revision = -1;
}

int Minimap::firstMapLine() const {
  const int lines = m_editor->blockCount();
  const int fit = std::max(1, height() / kLineHeight);
  if (lines <= fit) return 0;
  // scroll along with the editor: top of the file at the top, end at the end
  const int first = m_editor->verticalScrollBar()->value();
  const int maxFirst = std::max(1, m_editor->verticalScrollBar()->maximum());
  return static_cast<int>(static_cast<qint64>(lines - fit) * std::clamp(first, 0, maxFirst) / maxFirst);
}

int Minimap::lineY(int line) const {
  const int y = (line - 1 - firstMapLine()) * kLineHeight;
  return y < 0 || y >= height() ? -1 : y;
}

int Minimap::lineAt(int y) const {
  return std::clamp(firstMapLine() + std::max(0, y) / kLineHeight + 1, 1, std::max(1, m_editor->blockCount()));
}

void Minimap::paintEvent(QPaintEvent* event) {
  QPainter p(this);
  using R = c64::theme::Role;
  const ThemeManager& theme = ThemeManager::instance();
  const QColor base = theme.color(R::Background);
  p.fillRect(event->rect(), base);
  const bool dark = base.lightness() < 128;
  const QRgb plain = theme.color(R::Text).rgb();
  auto alpha = [](QColor c, int a) {
    c.setAlpha(a);
    return c;
  };
  const int first = firstMapLine();
  const int rows = height() / kLineHeight + 1;
  const int vFirst = m_editor->verticalScrollBar()->value();
  const int vCount = m_editor->visibleLineCount();
  const int cursorLine = m_editor->textCursor().blockNumber() + 1;
  const int execLine = m_editor->executionLine();
  const QList<int> errorList = m_editor->errorLines();
  const QSet<int> errors(errorList.begin(), errorList.end());
  QSet<int> bps;
  for (const auto& b : m_editor->breakpoints()) bps.insert(b.line);

  // full-width marks under the text
  auto band = [&](int line, const QColor& c) {
    const int y = (line - 1 - first) * kLineHeight;
    if (y >= -kLineHeight && y < height()) p.fillRect(QRect(0, y, width(), kLineHeight), c);
  };
  band(cursorLine, dark ? QColor(255, 255, 255, 40) : QColor(0, 0, 0, 30));
  for (int e : errors) band(e, alpha(theme.color(R::ErrorMarker), 110));
  if (execLine > 0) band(execLine, alpha(theme.color(R::DebuggerMarker), 150));

  // the text, in syntax colors (0.75 alpha so the marks show through)
  QTextBlock block = m_editor->document()->findBlockByNumber(first);
  for (int row = 0; row < rows && block.isValid(); ++row, block = block.next()) {
    auto* data = static_cast<MapLine*>(block.userData());
    if (!data) {
      data = new MapLine;
      block.setUserData(data);
    }
    if (data->revision != block.revision()) {
      buildRuns(block, plain, *data);
      ++m_runsBuilt;
    }
    const int y = row * kLineHeight;
    for (const MapRun& r : data->runs) {
      QColor c = QColor::fromRgb(r.color);
      c.setAlpha(190);
      p.fillRect(QRect(4 + r.x, y, r.len, kLineHeight), c);
    }
  }

  // breakpoints: red dots at the left edge
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(Qt::NoPen);
  p.setBrush(theme.color(R::Breakpoint));
  for (int b : bps) {
    const int y = (b - 1 - first) * kLineHeight;
    if (y >= -4 && y < height()) p.drawEllipse(QRectF(0, y + kLineHeight / 2.0 - 2, 4, 4));
  }

  // solid marks at the right edge, so they show at any size: errors red, the debugger's line yellow
  p.setRenderHint(QPainter::Antialiasing, false);
  auto edge = [&](int line, const QColor& c) {
    const int y = (line - 1 - first) * kLineHeight;
    if (y >= -kLineHeight && y < height()) p.fillRect(QRect(width() - 4, y, 4, std::max(kLineHeight, 3)), c);
  };
  for (int m : m_editor->searchMatchLines()) {   // find matches: orange, a little left of the edge
    const int y = (m - 1 - first) * kLineHeight;
    if (y >= -kLineHeight && y < height())
      p.fillRect(QRect(width() - 9, y, 4, std::max(kLineHeight, 2)), theme.color(R::SearchMarker));
  }
  for (int e : errors) edge(e, theme.color(R::ErrorMarker));
  if (execLine > 0) edge(execLine, theme.color(R::DebuggerMarker));

  // the part of the file in view
  const QRect view(0, (vFirst - first) * kLineHeight, width() - 1, vCount * kLineHeight);
  p.setRenderHint(QPainter::Antialiasing, false);
  p.setBrush(dark ? QColor(255, 255, 255, 28) : QColor(0, 0, 0, 22));
  p.setPen(dark ? QColor(255, 255, 255, 60) : QColor(0, 0, 0, 50));
  p.drawRect(view);
  // a separator from the text
  p.setPen(dark ? base.lighter(160) : base.darker(125));
  p.drawLine(0, 0, 0, height());
}

void Minimap::scrollTo(int y) {
  // centre the editor on the line under the mouse
  const int line = lineAt(y);
  m_editor->verticalScrollBar()->setValue(line - 1 - m_editor->visibleLineCount() / 2);
}

void Minimap::mousePressEvent(QMouseEvent* event) {
  if (event->button() != Qt::LeftButton) return;
  scrollTo(qRound(event->position().y()));
  event->accept();
}

void Minimap::mouseMoveEvent(QMouseEvent* event) {
  if (event->buttons() & Qt::LeftButton) scrollTo(qRound(event->position().y()));
}

void Minimap::wheelEvent(QWheelEvent* event) { QCoreApplication::sendEvent(m_editor->viewport(), event); }

// ------------------------------------------------------------------ editor

namespace {
constexpr int kMarkerWidth = 18;   // breakpoint / current-line column left of the numbers

class LineNumberArea : public QWidget {
public:
  explicit LineNumberArea(CodeEditor* editor) : QWidget(editor), m_editor(editor) {
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setToolTip(QObject::tr("Click to toggle breakpoint"));
    setObjectName("BreakpointGutter");
  }
  QSize sizeHint() const override { return {m_editor->lineNumberAreaWidth(), 0}; }

protected:
  void paintEvent(QPaintEvent* event) override { m_editor->paintLineNumbers(event); }
  void mousePressEvent(QMouseEvent* event) override {
    if (event->button() == Qt::LeftButton) {
      m_editor->lineNumberAreaClicked(event->position().toPoint());
      event->accept();
    }
  }
  void mouseReleaseEvent(QMouseEvent* event) override { event->accept(); }
  void mouseMoveEvent(QMouseEvent* event) override { m_editor->lineNumberAreaHovered(qRound(event->position().y())); }
  void leaveEvent(QEvent*) override { m_editor->lineNumberAreaHovered(-1); }

private:
  CodeEditor* m_editor;
};
}  // namespace

CodeEditor::CodeEditor(QWidget* parent) : QPlainTextEdit(parent) {
  setLineWrapMode(QPlainTextEdit::NoWrap);
  viewport()->setMouseTracking(true);   // the pointing hand over links while Option is held

  m_lineNumbers = new LineNumberArea(this);
  m_minimap = new Minimap(this);
  m_minimapOn = minimapSetting();
  m_minimap->setVisible(m_minimapOn);

  connect(this, &QPlainTextEdit::blockCountChanged, this, &CodeEditor::updateMargins);
  connect(this, &QPlainTextEdit::updateRequest, this, &CodeEditor::updateLineNumberArea);
  connect(this, &QPlainTextEdit::cursorPositionChanged, this, &CodeEditor::updateExtraSelections);
  // the minimap follows scrolling, edits and highlighting (a /* comment */ recolors lines below)
  connect(verticalScrollBar(), &QScrollBar::valueChanged, m_minimap, qOverload<>(&QWidget::update));
  connect(document(), &QTextDocument::contentsChanged, m_minimap, qOverload<>(&QWidget::update));
  connect(document()->documentLayout(), &QAbstractTextDocumentLayout::updateBlock, m_minimap, [this](const QTextBlock& b) {
    Minimap::invalidate(b);   // recolored by the highlighter
    m_minimap->update();
  });
  connect(this, &CodeEditor::breakpointToggled, m_minimap, qOverload<>(&QWidget::update));
  connect(this, &CodeEditor::breakpointChanged, m_minimap, qOverload<>(&QWidget::update));
  connect(&ThemeManager::instance(), &ThemeManager::changed, this, &CodeEditor::applyTheme);
  applyTheme();
}

void CodeEditor::applyTheme() {
  using R = c64::theme::Role;
  const ThemeManager& theme = ThemeManager::instance();
  QFont font = theme.editorFont();
  // BASIC as the C64 shows it: with the C64 font, its upper case and graphics set does it
  if (auto* b = qobject_cast<BasicHighlighter*>(m_highlighter)) {
    const std::optional<QFont> c64 = basicUppercaseSetting() ? theme.basicC64Font() : std::nullopt;
    if (c64) font = *c64;
    b->setDisplay(!basicUppercaseSetting() ? BasicHighlighter::Display::AsTyped
                  : c64                    ? BasicHighlighter::Display::C64Font
                                           : BasicHighlighter::Display::Uppercase);
  }
  setFont(font);
  document()->setDefaultFont(font);
  setTabStopDistance(QFontMetricsF(font).horizontalAdvance(' ') * 4);
  QPalette pal = palette();
  for (auto group : {QPalette::Active, QPalette::Inactive}) {
    pal.setColor(group, QPalette::Base, theme.color(R::Background));
    pal.setColor(group, QPalette::Text, theme.color(R::Text));
    pal.setColor(group, QPalette::Highlight, theme.color(R::Selection));
    pal.setColor(group, QPalette::HighlightedText, theme.color(R::SelectionText));
  }
  setPalette(pal);
  viewport()->setPalette(pal);
  if (auto* k = qobject_cast<KickAssHighlighter*>(m_highlighter)) k->applyScheme();
  if (auto* b = qobject_cast<BasicHighlighter*>(m_highlighter)) b->applyScheme();
  if (m_highlighter) {
    // recoloring is not an edit: keep the undo stack and the modified flag as they are
    const bool modified = document()->isModified();
    m_highlighter->rehighlight();
    document()->setModified(modified);
  }
  for (QTextBlock b = document()->begin(); b.isValid(); b = b.next()) Minimap::invalidate(b);
  updateMargins();
  QResizeEvent re(size(), size());
  resizeEvent(&re);
  updateExtraSelections();
  m_lineNumbers->update();
  m_minimap->update();
  viewport()->update();
}

bool CodeEditor::loadFile(const QString& path) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return false;
  // sources are UTF-8 (older ones may be Latin-1; Qt replaces invalid bytes)
  delete m_highlighter;
  if (path.endsWith(".bas", Qt::CaseInsensitive)) m_highlighter = new BasicHighlighter(document());
  else m_highlighter = new KickAssHighlighter(document());
  applyTheme();   // the font and display of the new kind of file
  m_breakpoints.clear();
  m_execLine = 0;
  setPlainText(QString::fromUtf8(f.readAll()));
  document()->setModified(false);
  m_savedText = toPlainText();
  m_path = path;
  return true;
}

void CodeEditor::setSourceText(const QString& text, bool basic) {
  delete m_highlighter;
  if (basic) m_highlighter = new BasicHighlighter(document());
  else m_highlighter = new KickAssHighlighter(document());
  applyTheme();
  m_breakpoints.clear();
  m_execLine = 0;
  setPlainText(text);
  document()->setModified(false);
  m_savedText = toPlainText();
}

bool CodeEditor::saveFile() {
  if (m_path.isEmpty()) return false;
  QSaveFile f(m_path);
  if (!f.open(QIODevice::WriteOnly)) return false;
  const QString text = toPlainText();
  f.write(text.toUtf8());
  if (!f.commit()) return false;
  m_savedText = text;
  document()->setModified(false);
  return true;
}

void CodeEditor::goToLine(int line, int column) {
  QTextBlock block = document()->findBlockByNumber(std::max(0, line - 1));
  if (!block.isValid()) return;
  QTextCursor c(block);
  c.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, std::max(0, std::min(column - 1, block.length() - 1)));
  setTextCursor(c);
  centerCursor();
  setFocus();
}

void CodeEditor::setErrorLines(const QList<int>& lines) {
  m_errorLines = lines;
  updateExtraSelections();
  m_lineNumbers->update();
}

int CodeEditor::lineNumberAreaWidth() const {
  int digits = 1;
  for (int max = std::max(1, blockCount()); max >= 10; max /= 10) ++digits;
  // a gap of most of a character before the text, so wide fonts (the C64's) don't run together
  return kMarkerWidth + 4 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * (std::max(3, digits) + 1);
}

void CodeEditor::updateMargins() {
  setViewportMargins(lineNumberAreaWidth(), findBarHeight(), m_minimapOn ? Minimap::kWidth : 0, 0);
}

int CodeEditor::findBarHeight() const { return m_findBar && m_findBar->isVisible() ? m_findBar->sizeHint().height() : 0; }

FindBar* CodeEditor::findBar() {
  if (!m_findBar) m_findBar = new FindBar(this);
  return m_findBar;
}

bool CodeEditor::findBarVisible() const { return m_findBar && m_findBar->isVisible(); }

void CodeEditor::findBarShown(bool) {
  updateMargins();
  QResizeEvent re(size(), size());
  resizeEvent(&re);
}

void CodeEditor::setSearchMatches(const QList<QPair<int, int>>& ranges) {
  m_searchMatches = ranges;
  m_searchLinesDirty = true;
  updateExtraSelections();
}

QList<int> CodeEditor::searchMatchLines() const {
  if (m_searchLinesDirty) {
    m_searchLinesCache.clear();
    int last = -1;
    for (const auto& r : m_searchMatches) {
      const int line = document()->findBlock(r.first).blockNumber() + 1;
      if (line != last) m_searchLinesCache.append(line);
      last = line;
    }
    m_searchLinesDirty = false;
  }
  return m_searchLinesCache;
}

void CodeEditor::resizeEvent(QResizeEvent* event) {
  QPlainTextEdit::resizeEvent(event);
  const QRect cr = contentsRect();
  const int top = findBarHeight();
  if (m_findBar) m_findBar->setGeometry(QRect(cr.left(), cr.top(), cr.width(), top));
  m_lineNumbers->setGeometry(QRect(cr.left(), cr.top() + top, lineNumberAreaWidth(), cr.height() - top));
  // between the text and the scroll bar (the viewport's right margin)
  const QRect vp = viewport()->geometry();
  m_minimap->setGeometry(QRect(vp.right() + 1, cr.top() + top, Minimap::kWidth, cr.height() - top));
}

bool CodeEditor::minimapSetting() { return QSettings().value("editor/minimap", true).toBool(); }

bool CodeEditor::basicUppercaseSetting() { return QSettings().value("editor/basicUppercase", true).toBool(); }

bool CodeEditor::basicUppercase() const {
  auto* b = qobject_cast<BasicHighlighter*>(m_highlighter);
  return b && b->display() != BasicHighlighter::Display::AsTyped;
}

void CodeEditor::insertFromMimeData(const QMimeData* source) {
  if (basicUppercase() && source && source->hasText()) {
    const QString text = source->text();
    bool upper = false, lower = false;
    for (QChar c : text) {
      upper |= c.isUpper();
      lower |= c.isLower();
    }
    // "10 PRINT "HELLO"" from a book or a web page: as the C64 shows it, not shifted keys
    if (upper && !lower) {
      textCursor().insertText(text.toLower());
      ensureCursorVisible();
      return;
    }
  }
  QPlainTextEdit::insertFromMimeData(source);
}

void CodeEditor::setMinimapVisible(bool on) {
  if (on == m_minimapOn) return;
  m_minimapOn = on;
  m_minimap->setVisible(on);
  updateMargins();
  QResizeEvent re(size(), size());
  resizeEvent(&re);
}

int CodeEditor::visibleLineCount() const { return std::max(1, viewport()->height() / std::max(1, fontMetrics().lineSpacing())); }

void CodeEditor::keyPressEvent(QKeyEvent* event) {
  if (event->key() == Qt::Key_Alt) updateLinkCursor(viewport()->mapFromGlobal(QCursor::pos()), event->modifiers());
  if (event->key() == Qt::Key_Escape && findBarVisible()) {
    m_findBar->close();
    return;
  }
  // BASIC shown as the C64 does: a letter typed without Shift is an unshifted key, also with
  // Caps Lock on (which would otherwise type shifted keys, graphics characters to petcat)
  if (basicUppercase() && event->text().size() == 1 && event->text()[0].isUpper() && event->text()[0].unicode() < 128 &&
      !(event->modifiers() & Qt::ShiftModifier)) {
    const QString lower = event->text().toLower();
    QKeyEvent unshifted(event->type(), event->key(), event->modifiers(), lower, event->isAutoRepeat(),
                        static_cast<ushort>(event->count()));
    QPlainTextEdit::keyPressEvent(&unshifted);
    return;
  }
  // Tab / Shift+Tab with several lines selected: indent / outdent them
  if (event->key() == Qt::Key_Backtab || (event->key() == Qt::Key_Tab && event->modifiers() == Qt::NoModifier)) {
    const auto l = EditTools::selectedLines(this, false);
    if (event->key() == Qt::Key_Backtab || l.last > l.first) {
      const std::string before = EditTools::linesText(this, l.first, l.last).toStdString();
      const std::string after = event->key() == Qt::Key_Tab ? c64::lines::indent(before, EditTools::indentUnit().toStdString())
                                                            : c64::lines::outdent(before, 4);
      EditTools::replaceLines(this, l.first, l.last, QString::fromStdString(after));
      return;
    }
  }
  // keep indentation on Enter
  if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
    const QString line = textCursor().block().text();
    QString indent;
    for (QChar c : line) {
      if (c != ' ' && c != '\t') break;
      indent += c;
    }
    QPlainTextEdit::keyPressEvent(event);
    insertPlainText(indent);
    return;
  }
  QPlainTextEdit::keyPressEvent(event);
}

void CodeEditor::updateLineNumberArea(const QRect& rect, int dy) {
  if (dy) m_lineNumbers->scroll(0, dy);
  else m_lineNumbers->update(0, rect.y(), m_lineNumbers->width(), rect.height());
}

void CodeEditor::updateExtraSelections() {
  QList<QTextEdit::ExtraSelection> sels;
  QTextEdit::ExtraSelection current;
  using R = c64::theme::Role;
  const ThemeManager& theme = ThemeManager::instance();
  current.format.setBackground(theme.color(R::CurrentLine));
  current.format.setProperty(QTextFormat::FullWidthSelection, true);
  current.cursor = textCursor();
  current.cursor.clearSelection();
  sels.append(current);

  if (m_execLine > 0) {
    QTextBlock block = document()->findBlockByNumber(m_execLine - 1);
    if (block.isValid()) {
      QTextEdit::ExtraSelection exec;
      exec.format.setBackground(theme.color(R::DebuggerLine));
      exec.format.setProperty(QTextFormat::FullWidthSelection, true);
      exec.cursor = QTextCursor(block);
      sels.append(exec);
    }
  }

  // every match of the find bar
  if (!m_searchMatches.isEmpty()) {
    QTextCharFormat hit;
    hit.setBackground(theme.color(R::SearchHit));
    for (const auto& r : m_searchMatches) {
      QTextEdit::ExtraSelection x;
      x.format = hit;
      x.cursor = QTextCursor(document());
      x.cursor.setPosition(r.first);
      x.cursor.setPosition(r.first + r.second, QTextCursor::KeepAnchor);
      sels.append(x);
    }
  }

  for (int line : m_errorLines) {
    QTextBlock block = document()->findBlockByNumber(line - 1);
    if (!block.isValid()) continue;
    QTextEdit::ExtraSelection err;
    err.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
    err.format.setUnderlineColor(theme.color(R::ErrorMarker));
    err.format.setBackground(theme.color(R::ErrorLine));
    err.format.setProperty(QTextFormat::FullWidthSelection, true);
    err.cursor = QTextCursor(block);
    sels.append(err);
  }
  setExtraSelections(sels);
  m_minimap->update();
}

void CodeEditor::paintLineNumbers(QPaintEvent* event) {
  using R = c64::theme::Role;
  const ThemeManager& theme = ThemeManager::instance();
  QPainter p(m_lineNumbers);
  p.setFont(font());
  const QColor base = theme.color(R::Gutter);
  p.fillRect(event->rect(), base);
  // the breakpoint margin: its own shaded column with a separator, so it reads as clickable
  const QColor margin = base.lightness() > 128 ? base.darker(112) : base.lighter(135);
  p.fillRect(QRect(0, event->rect().top(), kMarkerWidth, event->rect().height()), margin);
  p.setPen(base.lightness() > 128 ? base.darker(135) : base.lighter(170));
  p.drawLine(kMarkerWidth, event->rect().top(), kMarkerWidth, event->rect().bottom());
  QTextBlock block = firstVisibleBlock();
  int number = block.blockNumber();
  int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
  int bottom = top + qRound(blockBoundingRect(block).height());
  const int current = textCursor().blockNumber();
  QHash<int, Breakpoint> bps;
  for (const auto& b : breakpoints()) bps.insert(b.line, b);
  while (block.isValid() && top <= event->rect().bottom()) {
    if (block.isVisible() && bottom >= event->rect().top()) {
      const bool isError = m_errorLines.contains(number + 1);
      p.setPen(isError ? theme.color(R::ErrorMarker) : theme.color(number == current ? R::CurrentLineNumber : R::LineNumber));
      const int gap = std::max(6, fontMetrics().horizontalAdvance(QLatin1Char('9')) * 3 / 4);
      p.drawText(0, top, m_lineNumbers->width() - gap, fontMetrics().height(), Qt::AlignRight, QString::number(number + 1));
      const int line = number + 1;
      const int h = fontMetrics().height();
      const int d = std::min(kMarkerWidth - 4, h - 2);
      const QRectF dot(2.0, top + (h - d) / 2.0, d, d);
      if (line == m_hoverLine && !bps.contains(line)) {
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        QColor faint = theme.color(R::Breakpoint);
        faint.setAlpha(70);
        p.setBrush(faint);   // faint dot: click here to set a breakpoint
        p.drawEllipse(dot);
      }
      if (bps.contains(line)) {
        // filled red: set; hollow red: disabled; hollow grey: no code there; white plus: condition
        const Breakpoint& b = bps[line];
        const bool unresolved = m_unresolved.contains(line);
        const bool hollow = unresolved || !b.enabled;
        const QColor red = theme.color(R::Breakpoint);
        p.setRenderHint(QPainter::Antialiasing, true);
        if (hollow) {
          p.setPen(QPen(unresolved ? theme.color(R::LineNumber) : red, 1.5));
          p.setBrush(Qt::NoBrush);
          p.drawEllipse(dot.adjusted(0.75, 0.75, -0.75, -0.75));
        } else {
          p.setPen(Qt::NoPen);
          p.setBrush(red);
          p.drawEllipse(dot);
        }
        if (!b.condition.trimmed().isEmpty() || b.ignoreCount > 0) {
          const QPointF c = dot.center();
          const double r = d * 0.26;
          p.setPen(QPen(hollow ? red : (red.lightness() > 150 ? QColor(Qt::black) : QColor(Qt::white)), 1.6, Qt::SolidLine,
                        Qt::FlatCap));
          p.drawLine(QPointF(c.x() - r, c.y()), QPointF(c.x() + r, c.y()));
          p.drawLine(QPointF(c.x(), c.y() - r), QPointF(c.x(), c.y() + r));
        }
      }
      if (line == m_execLine) {
        p.setRenderHint(QPainter::Antialiasing, true);
        QPainterPath arrow;
        const double cy = top + h / 2.0;
        arrow.moveTo(2, cy - d / 4.0);
        arrow.lineTo(2 + d / 2.0, cy - d / 4.0);
        arrow.lineTo(2 + d / 2.0, cy - d / 2.0);
        arrow.lineTo(2 + d, cy);
        arrow.lineTo(2 + d / 2.0, cy + d / 2.0);
        arrow.lineTo(2 + d / 2.0, cy + d / 4.0);
        arrow.lineTo(2, cy + d / 4.0);
        arrow.closeSubpath();
        const QColor marker = theme.color(R::DebuggerMarker);
        p.setPen(QPen(marker.lightness() > 128 ? marker.darker(160) : marker.lighter(160), 1));
        p.setBrush(marker);
        p.drawPath(arrow);
      }
    }
    block = block.next();
    top = bottom;
    bottom = top + qRound(blockBoundingRect(block).height());
    ++number;
  }
}

// ------------------------------------------------------------------ breakpoints

QList<CodeEditor::Breakpoint> CodeEditor::breakpoints() const {
  QMap<int, Breakpoint> byLine;   // lines merged by editing keep the first breakpoint
  for (const auto& m : m_breakpoints) {
    const int line = m.cursor.block().blockNumber() + 1;
    if (!byLine.contains(line)) byLine.insert(line, {line, m.enabled, m.condition, m.ignoreCount});
  }
  return byLine.values();
}

void CodeEditor::setBreakpoints(const QList<Breakpoint>& breakpoints) {
  m_breakpoints.clear();
  for (const auto& b : breakpoints) {
    QTextBlock block = document()->findBlockByNumber(b.line - 1);
    if (block.isValid()) m_breakpoints.append({QTextCursor(block), b.enabled, b.condition, b.ignoreCount});
  }
  m_lineNumbers->update();
}

bool CodeEditor::setBreakpointProperties(const Breakpoint& b) {
  bool found = false;
  for (auto& m : m_breakpoints)
    if (m.cursor.block().blockNumber() + 1 == b.line) {
      m.enabled = b.enabled;
      m.condition = b.condition;
      m.ignoreCount = b.ignoreCount;
      found = true;
    }
  if (!found) return false;
  m_lineNumbers->update();
  emit breakpointChanged(b.line);
  return true;
}

QList<int> CodeEditor::breakpointLines() const {
  QList<int> out;
  for (const auto& b : breakpoints()) out.append(b.line);
  return out;
}

void CodeEditor::setBreakpointLines(const QList<int>& lines) {
  QList<Breakpoint> bps;
  for (int line : lines) bps.append({line, true, {}, 0});
  setBreakpoints(bps);
}

bool CodeEditor::toggleBreakpoint(int line) {
  QTextBlock block = document()->findBlockByNumber(line - 1);
  if (!block.isValid()) return false;
  bool removed = false;
  for (auto it = m_breakpoints.begin(); it != m_breakpoints.end();) {
    if (it->cursor.block() == block) {
      it = m_breakpoints.erase(it);   // also drops duplicates left by merged lines
      removed = true;
    } else {
      ++it;
    }
  }
  if (!removed) m_breakpoints.append({QTextCursor(block), true, {}, 0});
  m_unresolved.remove(line);
  m_lineNumbers->update();
  emit breakpointToggled(line, !removed);
  return !removed;
}

void CodeEditor::setUnresolvedBreakpointLines(const QSet<int>& lines) {
  m_unresolved = lines;
  m_lineNumbers->update();
}

void CodeEditor::setExecutionLine(int line) {
  if (m_execLine == line) return;
  m_execLine = line;
  updateExtraSelections();
  m_lineNumbers->update();
}

void CodeEditor::lineNumberAreaClicked(const QPoint& pos) {
  const QTextCursor c = cursorForPosition(QPoint(0, pos.y()));
  if (!c.block().isValid()) return;
  toggleBreakpoint(c.block().blockNumber() + 1);
}

int CodeEditor::breakpointMarginWidth() { return kMarkerWidth; }

int CodeEditor::lineCenterY(int line) const {
  QTextBlock block = document()->findBlockByNumber(line - 1);
  if (!block.isValid() || !block.isVisible()) return -1;
  const QRectF r = blockBoundingGeometry(block).translated(contentOffset());
  if (r.bottom() < 0 || r.top() > viewport()->height()) return -1;
  return qRound(r.top() + fontMetrics().height() / 2.0);
}

void CodeEditor::lineNumberAreaHovered(int y) {
  int line = 0;
  if (y >= 0) {
    const QTextCursor c = cursorForPosition(QPoint(0, y));
    if (c.block().isValid()) line = c.block().blockNumber() + 1;
  }
  if (line == m_hoverLine) return;
  m_hoverLine = line;
  m_lineNumbers->update();
}

QString CodeEditor::wordAt(const QPoint& viewportPos) const {
  const QTextCursor c = cursorForPosition(viewportPos);
  const QString text = c.block().text();
  int b = c.positionInBlock(), e = b;
  auto isWord = [](QChar ch) { return ch.isLetterOrNumber() || ch == '_' || ch == '.'; };
  while (b > 0 && isWord(text[b - 1])) --b;
  while (e < text.size() && isWord(text[e])) ++e;
  QString w = text.mid(b, e - b);
  while (w.startsWith('.')) w.remove(0, 1);
  while (w.endsWith('.')) w.chop(1);
  if (w.isEmpty() || !(w[0].isLetter() || w[0] == '_')) return {};
  return w;
}

QUrl CodeEditor::linkAt(const QPoint& viewportPos) const {
  const QTextCursor c = cursorForPosition(viewportPos);
  if (!c.block().isValid()) return {};
  // the core works on bytes: keep one byte per character so the column stays the same
  const QString text = c.block().text();
  std::string line(static_cast<std::size_t>(text.size()), '?');
  for (qsizetype i = 0; i < text.size(); ++i)
    if (text[i].unicode() < 128) line[static_cast<std::size_t>(i)] = static_cast<char>(text[i].unicode());
  const int column = c.positionInBlock();
  if (auto url = c64::links::urlAt(line, column)) return QUrl(QString::fromStdString(*url));
  const bool basic = qobject_cast<BasicHighlighter*>(m_highlighter) != nullptr;
  if (!basic)
    if (auto opcode = c64::links::opcodeAt(line, column)) return QUrl(QString::fromStdString(c64::links::opcodeUrl(*opcode)));
  if (auto address = c64::links::addressAt(line, column, basic))
    return QUrl(QString::fromStdString(c64::links::memoryMapUrl(*address)));
  return {};
}

bool CodeEditor::openLinkAt(const QPoint& viewportPos) {
  const QUrl url = linkAt(viewportPos);
  if (!url.isValid() || url.isEmpty()) return false;
  branding::openUrl(url);
  return true;
}

// Option (Alt) + click opens the link under the mouse instead of moving the cursor.
void CodeEditor::mousePressEvent(QMouseEvent* event) {
  if (event->button() == Qt::LeftButton && (event->modifiers() & Qt::AltModifier) && openLinkAt(event->position().toPoint())) {
    event->accept();
    return;
  }
  QPlainTextEdit::mousePressEvent(event);
}

void CodeEditor::mouseMoveEvent(QMouseEvent* event) {
  updateLinkCursor(event->position().toPoint(), event->modifiers());
  QPlainTextEdit::mouseMoveEvent(event);
}

void CodeEditor::keyReleaseEvent(QKeyEvent* event) {
  // letting go of Option puts the text cursor back
  if (event->key() == Qt::Key_Alt) updateLinkCursor(viewport()->mapFromGlobal(QCursor::pos()), event->modifiers());
  QPlainTextEdit::keyReleaseEvent(event);
}

// With Option held over a link, the mouse shows a pointing hand, as in a browser.
void CodeEditor::updateLinkCursor(const QPoint& viewportPos, Qt::KeyboardModifiers modifiers) {
  const bool link = (modifiers & Qt::AltModifier) && !linkAt(viewportPos).isEmpty();
  viewport()->setCursor(link ? Qt::PointingHandCursor : Qt::IBeamCursor);
}

void CodeEditor::contextMenuEvent(QContextMenuEvent* event) {
  QMenu* menu = createStandardContextMenu(event->pos());
  const int line = cursorForPosition(event->pos()).block().blockNumber() + 1;
  menu->addSeparator();
  QAction* toggle = menu->addAction(tr("Toggle Breakpoint"), this, [this, line] { toggleBreakpoint(line); });
  toggle->setShortcuts(keybindings::keys("actionToggleBreakpoint"));
  toggle->setObjectName("ToggleBreakpointContext");
  if (breakpointLines().contains(line)) {
    Breakpoint b;
    for (const auto& x : breakpoints())
      if (x.line == line) b = x;
    QAction* en = menu->addAction(b.enabled ? tr("Disable Breakpoint") : tr("Enable Breakpoint"), this, [this, b] {
      Breakpoint c = b;
      c.enabled = !c.enabled;
      setBreakpointProperties(c);
    });
    en->setObjectName("EnableBreakpointContext");
    menu->addAction(tr("Breakpoint Condition…"), this, [this, line] { emit editBreakpointRequested(line); })
        ->setObjectName("EditBreakpointContext");
  }
  // the link under the mouse, as Option-click opens it
  if (const QUrl link = linkAt(event->pos()); !link.isEmpty()) {
    const bool navigator = link.toString().startsWith(c64::links::kMemoryMapUrl);
    QString title = tr("Open Link");
    if (navigator && link.fragment().startsWith("/opcodes/"))
      title = tr("Open %1 in the Opcode Table").arg(wordAt(event->pos()).section('.', 0, 0).toUpper());
    else if (navigator)
      title = tr("Open $%1 in the Memory Map").arg(link.fragment().section('/', -1));
    QAction* open = menu->addAction(title, this, [link] { branding::openUrl(link); });
    open->setObjectName("OpenLinkContext");
    open->setToolTip(link.toString());
  }
  QAction* run = menu->addAction(tr("Run to Cursor"), this, [this, line] { emit runToCursorRequested(line); });
  run->setObjectName("RunToCursorContext");
  const QString word = wordAt(event->pos());
  if (!word.isEmpty()) {
    QAction* watch = menu->addAction(tr("Add Watch \"%1\"").arg(word), this, [this, word] { emit addWatchRequested(word); });
    watch->setObjectName("AddWatchContext");
  }
  if (contextTools) {
    const QList<QAction*> tools = contextTools();
    if (!tools.isEmpty()) {
      menu->addSeparator();
      menu->addActions(tools);
    }
  }
  menu->exec(event->globalPos());
  delete menu;
}
