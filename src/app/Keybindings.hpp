#pragma once
// The keyboard shortcuts of the menu commands: their defaults, the ones the user chose
// (QSettings), and Preferences > Keybindings, where they are changed.
//
// A command is a menu action with an objectName ("actionBuild"); the name is its id in the
// settings, so renaming one loses the user's shortcut for it. The code that makes a menu gives
// each action its default shortcut, and MainWindow calls install() once its menus are complete.

#include <QKeySequence>
#include <QList>
#include <QMap>
#include <QString>
#include <QWidget>

#include <functional>

class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QMenuBar;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace keybindings {

using Keys = QList<QKeySequence>;
using Bindings = QMap<QString, Keys>;   // command id -> its shortcuts (none: an empty list)

struct Command {
  QString id;      // the action's objectName
  QString menu;    // "Build"
  QString title;   // "Build & Run on Ultimate", or "Find › Find Next" in a submenu
  Keys defaults;
  bool fixed = false;   // macOS or the text fields own its shortcut (Quit, Copy ...)
};

// An action whose text changes with the editor in front sets this property to the title to list.
inline constexpr const char* kTitleProperty = "keybindingTitle";

// Lists the menus' commands and gives them the user's shortcuts. applied is called now and each
// time the shortcuts change, for texts that show one (tool tips), as long as owner lives.
void install(QMenuBar* menus, QObject* owner, std::function<void()> applied);

const QList<Command>& commands();   // in menu order; empty before the first install()
Bindings defaults();
Bindings load();                        // the defaults with the user's changes
void save(const Bindings& bindings);   // stores what differs from the defaults and applies it in every window

// While a shortcut is being typed, the menus must not have any: macOS hands Cmd+W and the like
// to the menu bar before the field sees them. suspend(false) gives them back.
void suspend(bool on);

// Why key can't be a command's shortcut (it types a character, macOS uses it ...); empty: it can.
QString problem(const QKeySequence& key);
// Gives command id only this key (none if empty) and takes it from the command that had it,
// whose id is returned (empty if it was free).
QString assign(Bindings& bindings, const QString& id, const QKeySequence& key);

Keys keys(const QString& id);   // a command's shortcuts now
// For a message: "Shift+Cmd+R", or the menu path ("Build > Build and Run") with no shortcut.
QString label(const QString& id);
QString words(const QKeySequence& key);   // "Shift+Cmd+R", as the help writes it

}  // namespace keybindings

// Preferences > Keybindings: every command by menu, a search field, and the editor for the
// selected command's shortcut. Nothing changes until save().
class KeybindingsPage : public QWidget {
  Q_OBJECT
public:
  explicit KeybindingsPage(QWidget* parent = nullptr);
  ~KeybindingsPage() override;
  bool eventFilter(QObject* object, QEvent* event) override;
  void save() const;
  QTreeWidget* list() const { return m_list; }
  bool select(const QString& id);

private:
  void fill();
  void refresh();   // the shortcut column, the buttons and the key field
  void filter(const QString& text);
  void change(const QKeySequence& key);
  void useDefault();
  void resetAll();
  const keybindings::Command* current() const;
  QString titleOf(const QString& id) const;

  keybindings::Bindings m_bindings;
  bool m_suspended = false;   // the key field has the focus
  QMap<QString, QTreeWidgetItem*> m_items;
  QLineEdit* m_search = nullptr;
  QTreeWidget* m_list = nullptr;
  QKeySequenceEdit* m_key = nullptr;
  QPushButton* m_remove = nullptr;
  QPushButton* m_default = nullptr;
  QPushButton* m_resetAll = nullptr;
  QLabel* m_message = nullptr;
};
