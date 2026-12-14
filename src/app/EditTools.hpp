#pragma once
// Edit menu tools for the source editors: BASIC (renumber, REM, crunch, ...) and Kick
// Assembler (re-indent, comments, mnemonics, number bases), plus line tools for any text.
// The text work is done by c64core/SourceTools; this applies it to a CodeEditor as one
// undo step, on the selected lines or the whole file.

#include "c64core/SourceTools.hpp"
#include "c64core/Toolchain.hpp"

#include <QDialog>
#include <QObject>
#include <QString>

#include <functional>
#include <optional>
#include <vector>

class CodeEditor;
class QAction;
class QCheckBox;
class QLabel;
class QMenu;
class QPushButton;
class QSpinBox;

enum class SourceKind { Basic, Asm, Text };
SourceKind sourceKind(const QString& path);

// Renumber Lines…: start, step and an optional range, with a live preview of the result.
class RenumberDialog : public QDialog {
  Q_OBJECT
public:
  RenumberDialog(const QString& text, int from, int to, bool rangeOn, QWidget* parent = nullptr);
  c64::basic::RenumberOptions options() const;

private:
  void update();
  QString m_text;
  QSpinBox* m_start = nullptr;
  QSpinBox* m_step = nullptr;
  QCheckBox* m_range = nullptr;
  QSpinBox* m_from = nullptr;
  QSpinBox* m_to = nullptr;
  QLabel* m_preview = nullptr;
  QPushButton* m_ok = nullptr;
};

// Insert Line Numbers…: start and step.
class LineNumbersDialog : public QDialog {
  Q_OBJECT
public:
  LineNumbersDialog(int start, int step, QWidget* parent = nullptr);
  int start() const;
  int step() const;

private:
  QSpinBox* m_start = nullptr;
  QSpinBox* m_step = nullptr;
};

class EditTools : public QObject {
  Q_OBJECT
public:
  EditTools(QWidget* window, std::function<CodeEditor*()> current);

  // adds the tools to the Edit menu
  void addTo(QMenu* edit);
  // the tools for this kind of editor, for its right-click menu (only the visible ones)
  QList<QAction*> contextActions() const;
  // shows the tools that fit the current editor (and so enables their shortcuts)
  void updateVisibility();

  // Cmd+L in a BASIC file: goes to a BASIC line number. False if there is no such line.
  bool goToBasicLine(CodeEditor* ed, int number);
  void goToBasicLineInteractive(CodeEditor* ed);   // asks for the number
  // before saving: re-indents an assembler file when "Format on save" is on
  void formatOnSave(CodeEditor* ed);

  static c64::kickass::FormatOptions formatOptions();   // from Preferences
  static bool formatOnSaveSetting();
  static QString indentUnit();                         // a tab, or 4 spaces

  // Replaces lines first..last (0-based) of the editor with text as one undo step. Keeps the
  // lines selected if they were, else the cursor on its line. False if nothing changed.
  static bool replaceLines(CodeEditor* ed, int first, int last, const QString& text);
  // the lines the selection covers (a selection ending at the start of a line leaves that
  // line out); without a selection, the whole file or just the cursor's line
  struct Lines {
    int first = 0;
    int last = 0;
    bool selection = false;
  };
  static Lines selectedLines(CodeEditor* ed, bool wholeFileWithoutSelection);
  static QString linesText(CodeEditor* ed, int first, int last);

  // the tools (tests trigger them; the menus show them)
  QAction* renumber = nullptr;
  QAction* insertNumbers = nullptr;
  QAction* toggleComment = nullptr;
  QAction* crunch = nullptr;
  QAction* addSpaces = nullptr;
  QAction* lowercaseCode = nullptr;
  QAction* lowercaseAll = nullptr;
  QAction* reindent = nullptr;
  QAction* lowercaseMnemonics = nullptr;
  QMenu* numberMenu = nullptr;
  QAction* toHex = nullptr;
  QAction* toDecimal = nullptr;
  QAction* toBinary = nullptr;
  QAction* indent = nullptr;
  QAction* outdent = nullptr;
  QAction* sortLines = nullptr;
  QAction* duplicate = nullptr;

  // dialogs and messages, replaceable by tests
  std::function<std::optional<c64::basic::RenumberOptions>(const QString& text, int from, int to, bool range)> askRenumber;
  std::function<bool(const QString& question)> askYesNo;
  std::function<std::optional<std::pair<int, int>>(int start, int step)> askLineNumbers;
  std::function<std::optional<int>(int current)> askBasicLine;
  std::function<void(const QString& message)> showError;
  std::function<void(const QString& message)> showStatus;
  std::function<void(const std::vector<c64::Diagnostic>&)> reportProblems;

private:
  CodeEditor* editor() const { return m_current ? m_current() : nullptr; }
  void doRenumber();
  void doInsertNumbers();
  void doToggleComment();
  void applyText(const std::function<std::string(const std::string&)>& tool, const QString& done, bool wholeFile = true);
  void doReindent();
  void doConvertNumbers(c64::kickass::NumberBase base);
  void doIndent(bool in);
  void doDuplicate();

  QWidget* m_window;
  std::function<CodeEditor*()> m_current;
  QList<QAction*> m_basic, m_asm, m_text, m_all;
  QList<QAction*> m_separators;
};
