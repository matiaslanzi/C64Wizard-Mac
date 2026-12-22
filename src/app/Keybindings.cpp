// The menu commands' keyboard shortcuts and Preferences > Keybindings (see Keybindings.hpp).

#include "Keybindings.hpp"

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace keybindings {
namespace {

struct Window {
  QPointer<QObject> owner;
  QMap<QString, QPointer<QAction>> actions;
  std::function<void()> applied;
};

QList<Command>& commandList() {
  static QList<Command> list;
  return list;
}

QList<Window>& windowList() {
  static QList<Window> list;
  return list;
}

QString tr(const char* text) { return QCoreApplication::translate("Keybindings", text); }

QString settingsKey(const QString& id) { return "keybindings/" + id; }

QString plainText(const QAction* a) {
  const QString title = a->property(kTitleProperty).toString();
  if (!title.isEmpty()) return title;
  // "&Build && Run" is "Build & Run" on screen
  QString text = a->text();
  text.replace("&&", QChar(1)).remove('&').replace(QChar(1), '&');
  return text;
}

// menus that list files, windows and lessons, not commands
bool listsContent(const QMenu* menu) {
  const QString n = menu->objectName();
  return n == "menuSamples" || n == "menuOpenRecent" || n == "menuOpenProjects" || n == "menuColorScheme" ||
         n.startsWith("menuTutorial_");
}

bool isFixed(const QAction* a) {
  // Qt gives the application menu's Quit and Preferences macOS's own shortcuts, whatever the action has
  if (a->menuRole() == QAction::QuitRole || a->menuRole() == QAction::PreferencesRole) return true;
  // every text field handles these itself, so another shortcut would only work in some places
  static const QStringList editing{"actionUndo", "actionRedo", "actionCut", "actionCopy", "actionPaste"};
  return editing.contains(a->objectName());
}

void collect(const QMenu* menu, const QString& top, const QString& path, QList<Command>& out,
             QMap<QString, QPointer<QAction>>& actions) {
  for (QAction* a : menu->actions()) {
    if (a->isSeparator()) continue;
    if (const QMenu* sub = a->menu()) {
      if (!listsContent(sub)) collect(sub, top, path + plainText(a) + QStringLiteral(" › "), out, actions);
      continue;
    }
    const QString id = a->objectName();
    if (id.isEmpty() || actions.contains(id)) continue;
    actions[id] = a;
    Keys keys;   // (a standard key and an explicit one can be the same: F1 for Help)
    for (const QKeySequence& k : a->shortcuts())
      if (!keys.contains(k)) keys << k;
    out.append({id, top, path + plainText(a), keys, isFixed(a)});
  }
}

void applyTo(const Window& w, const Bindings& bindings) {
  for (auto it = w.actions.begin(); it != w.actions.end(); ++it)
    if (it.value() && it.value()->shortcuts() != bindings.value(it.key())) it.value()->setShortcuts(bindings.value(it.key()));
  if (w.applied) w.applied();
}

const Command* find(const QString& id) {
  for (const Command& c : commandList())
    if (c.id == id) return &c;
  return nullptr;
}

}  // namespace

void install(QMenuBar* menus, QObject* owner, std::function<void()> applied) {
  Window w{owner, {}, std::move(applied)};
  QList<Command> found;
  for (QAction* a : menus->actions())
    if (a->menu()) collect(a->menu(), plainText(a), {}, found, w.actions);
  // every window has the same menus, so the first one's list serves them all
  if (commandList().isEmpty()) commandList() = found;
  windowList().removeIf([](const Window& x) { return !x.owner; });
  windowList().append(w);
  applyTo(w, load());
}

const QList<Command>& commands() { return commandList(); }

Bindings defaults() {
  Bindings b;
  for (const Command& c : commandList()) b[c.id] = c.defaults;
  return b;
}

Bindings load() {
  const QSettings s;
  Bindings b = defaults();
  Keys chosen;
  QStringList changed;
  for (const Command& c : commandList()) {
    if (c.fixed || !s.contains(settingsKey(c.id))) continue;
    Keys keys;
    for (const QKeySequence& k : QKeySequence::listFromString(s.value(settingsKey(c.id)).toString()))
      if (!k.isEmpty() && problem(k).isEmpty() && !chosen.contains(k)) keys << k;
    b[c.id] = keys;
    chosen << keys;
    changed << c.id;
  }
  // a default the user gave to another command (a later version may add such a default)
  for (auto it = b.begin(); it != b.end(); ++it)
    if (!changed.contains(it.key())) it->removeIf([&](const QKeySequence& k) { return chosen.contains(k); });
  return b;
}

void save(const Bindings& bindings) {
  {
    QSettings s;
    for (const Command& c : commandList()) {
      const Keys keys = bindings.value(c.id, c.defaults);
      if (c.fixed || keys == c.defaults) s.remove(settingsKey(c.id));
      else s.setValue(settingsKey(c.id), QKeySequence::listToString(keys));
    }
  }
  const Bindings now = load();
  windowList().removeIf([](const Window& x) { return !x.owner; });
  const QList<Window> all = windowList();
  for (const Window& w : all) applyTo(w, now);
}

void suspend(bool on) {
  const QList<Window> all = windowList();
  if (!on) {
    const Bindings now = load();
    for (const Window& w : all) applyTo(w, now);
    return;
  }
  for (const Window& w : all)
    for (const auto& a : w.actions)
      if (a) a->setShortcuts(Keys{});
}

QString problem(const QKeySequence& key) {
  if (key.isEmpty()) return {};
  if (key.count() > 1) return tr("Use a single key combination.");
  const int k = key[0].key();
  const Qt::KeyboardModifiers m = key[0].keyboardModifiers();
  const bool functionKey = k >= Qt::Key_F1 && k <= Qt::Key_F35;
  // Qt's Control is the Command key and its Meta the Control key on macOS
  if (!functionKey && !(m & (Qt::ControlModifier | Qt::MetaModifier)))
    return tr("%1 is needed for typing. Add Cmd or Ctrl, or use a function key.").arg(words(key));
  static const QList<std::pair<QKeySequence, const char*>> system{
      {QKeySequence(Qt::CTRL | Qt::Key_H), "Hide C64Wizard"}, {QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_H), "Hide Others"},
      {QKeySequence(Qt::CTRL | Qt::Key_A), "Select All"},     {QKeySequence(Qt::CTRL | Qt::Key_Tab), "switching apps"},
      {QKeySequence(Qt::CTRL | Qt::Key_Space), "Spotlight"},
  };
  for (const auto& [reserved, use] : system)
    if (key == reserved) return tr("%1 belongs to macOS (%2).").arg(words(key), tr(use));
  for (const Command& c : commandList())
    if (c.fixed && c.defaults.contains(key)) return tr("%1 is always %2.").arg(words(key), c.title);
  return {};
}

QString assign(Bindings& bindings, const QString& id, const QKeySequence& key) {
  QString from;
  if (!key.isEmpty())
    for (auto it = bindings.begin(); it != bindings.end(); ++it)
      if (it.key() != id && it->removeAll(key) > 0) from = it.key();
  bindings[id] = key.isEmpty() ? Keys{} : Keys{key};
  return from;
}

Keys keys(const QString& id) { return load().value(id); }

QString words(const QKeySequence& key) {
  if (key.isEmpty()) return {};
  const Qt::KeyboardModifiers m = key[0].keyboardModifiers();
  QString s;
  if (m & Qt::MetaModifier) s += "Ctrl+";
  if (m & Qt::AltModifier) s += "Option+";
  if (m & Qt::ShiftModifier) s += "Shift+";
  if (m & Qt::ControlModifier) s += "Cmd+";
  return s + QKeySequence(key[0].key()).toString(QKeySequence::PortableText);
}

QString label(const QString& id) {
  const Command* c = find(id);
  if (!c) return {};
  const Keys now = keys(id);
  if (!now.isEmpty()) return words(now.first());
  return c->menu + " > " + QString(c->title).replace(QStringLiteral("›"), ">");
}

}  // namespace keybindings

// ==================================================================== Preferences > Keybindings

using keybindings::Command;
using keybindings::Keys;

namespace {
constexpr int kIdRole = Qt::UserRole + 1;

QString keysText(const Keys& keys) {
  QStringList out;
  for (const QKeySequence& k : keys) out << k.toString(QKeySequence::NativeText);
  return out.join(QStringLiteral(", "));
}
}  // namespace

KeybindingsPage::KeybindingsPage(QWidget* parent) : QWidget(parent), m_bindings(keybindings::load()) {
  m_search = new QLineEdit(this);
  m_search->setObjectName("editKeybindingSearch");
  m_search->setPlaceholderText(tr("Search commands or shortcuts (such as build, or Shift+Cmd+R)"));
  m_search->setClearButtonEnabled(true);

  m_list = new QTreeWidget(this);
  m_list->setObjectName("keybindingsList");
  m_list->setHeaderLabels({tr("Command"), tr("Shortcut")});
  m_list->setUniformRowHeights(true);
  m_list->header()->setStretchLastSection(false);
  m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
  m_list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

  m_key = new QKeySequenceEdit(this);
  m_key->setObjectName("editKeybinding");
  m_key->setMaximumSequenceLength(1);
  m_key->setToolTip(tr("Click here, then press the new shortcut"));
  m_key->installEventFilter(this);
  m_remove = new QPushButton(tr("Remove"), this);
  m_remove->setObjectName("buttonKeybindingRemove");
  m_remove->setToolTip(tr("Leave the command without a shortcut"));
  m_default = new QPushButton(tr("Use Default"), this);
  m_default->setObjectName("buttonKeybindingDefault");
  m_resetAll = new QPushButton(tr("Reset All"), this);
  m_resetAll->setObjectName("buttonKeybindingResetAll");
  m_resetAll->setToolTip(tr("Every command's default shortcut; Cancel still keeps yours"));
  for (QPushButton* b : {m_remove, m_default, m_resetAll}) b->setAutoDefault(false);
  m_message = new QLabel(this);
  m_message->setObjectName("labelKeybindingMessage");
  m_message->setWordWrap(true);

  auto* row = new QHBoxLayout;
  row->addWidget(new QLabel(tr("Shortcut:"), this));
  row->addWidget(m_key, 1);
  row->addWidget(m_remove);
  row->addWidget(m_default);
  row->addSpacing(16);
  row->addWidget(m_resetAll);
  auto* layout = new QVBoxLayout(this);
  layout->addWidget(m_search);
  layout->addWidget(m_list, 1);
  layout->addLayout(row);
  layout->addWidget(m_message);

  fill();
  connect(m_search, &QLineEdit::textChanged, this, &KeybindingsPage::filter);
  connect(m_list, &QTreeWidget::currentItemChanged, this, [this] {
    m_message->clear();
    refresh();
  });
  // a double click on a command goes straight to typing its shortcut
  connect(m_list, &QTreeWidget::itemDoubleClicked, this, [this] {
    if (m_key->isEnabled()) m_key->setFocus();
  });
  // the field empties itself as each new shortcut starts; Remove is what takes one away
  connect(m_key, &QKeySequenceEdit::keySequenceChanged, this, [this](const QKeySequence& key) {
    if (!key.isEmpty()) change(key);
  });
  connect(m_remove, &QPushButton::clicked, this, [this] { change({}); });
  connect(m_default, &QPushButton::clicked, this, &KeybindingsPage::useDefault);
  connect(m_resetAll, &QPushButton::clicked, this, &KeybindingsPage::resetAll);
  refresh();
}

KeybindingsPage::~KeybindingsPage() {
  if (m_suspended) keybindings::suspend(false);
}

bool KeybindingsPage::eventFilter(QObject* object, QEvent* event) {
  // hiding too: OK and Cancel close the dialog with the focus still in the field
  const bool in = event->type() == QEvent::FocusIn;
  const bool out = event->type() == QEvent::FocusOut || event->type() == QEvent::Hide;
  if (object == m_key && ((in && !m_suspended) || (out && m_suspended))) {
    m_suspended = in;
    keybindings::suspend(in);
  }
  return QWidget::eventFilter(object, event);
}

void KeybindingsPage::fill() {
  QMap<QString, QTreeWidgetItem*> menus;
  for (const Command& c : keybindings::commands()) {
    QTreeWidgetItem*& menu = menus[c.menu];
    if (!menu) {
      menu = new QTreeWidgetItem(m_list, {c.menu});
      menu->setFlags(Qt::ItemIsEnabled);
      QFont f = menu->font(0);
      f.setBold(true);
      menu->setFont(0, f);
    }
    auto* item = new QTreeWidgetItem(menu, {c.title});
    item->setData(0, kIdRole, c.id);
    if (c.fixed) {
      const QString why = tr("This shortcut is the same in every Mac app and can't be changed");
      for (int column : {0, 1}) {
        item->setForeground(column, palette().brush(QPalette::Disabled, QPalette::Text));
        item->setToolTip(column, why);
      }
    }
    m_items[c.id] = item;
  }
  m_list->expandAll();
}

const Command* KeybindingsPage::current() const {
  const QTreeWidgetItem* item = m_list->currentItem();
  const QString id = item ? item->data(0, kIdRole).toString() : QString();
  for (const Command& c : keybindings::commands())
    if (!id.isEmpty() && c.id == id) return &c;
  return nullptr;
}

QString KeybindingsPage::titleOf(const QString& id) const {
  for (const Command& c : keybindings::commands())
    if (c.id == id) return c.title;
  return id;
}

bool KeybindingsPage::select(const QString& id) {
  QTreeWidgetItem* item = m_items.value(id);
  if (item) m_list->setCurrentItem(item);
  return item != nullptr;
}

void KeybindingsPage::refresh() {
  bool anyChanged = false;
  for (const Command& c : keybindings::commands()) {
    const Keys keys = m_bindings.value(c.id);
    const bool changed = keys != c.defaults;
    anyChanged |= changed;
    QTreeWidgetItem* item = m_items.value(c.id);
    item->setText(1, keysText(keys));
    // changed ones stand out
    QFont f = item->font(1);
    f.setBold(changed);
    item->setFont(1, f);
  }
  const Command* c = current();
  const bool editable = c && !c->fixed;
  const Keys keys = c ? m_bindings.value(c->id) : Keys{};
  {
    const QSignalBlocker block(m_key);
    m_key->setKeySequence(keys.isEmpty() ? QKeySequence() : keys.first());
  }
  m_key->setEnabled(editable);
  m_remove->setEnabled(editable && !keys.isEmpty());
  m_default->setEnabled(editable && keys != c->defaults);
  m_resetAll->setEnabled(anyChanged);
  if (!c && m_message->text().isEmpty()) m_message->setText(tr("Choose a command, then click Shortcut and press the keys."));
  else if (c && c->fixed) m_message->setText(tr("%1 is the same in every Mac app and can't be changed.").arg(c->title));
}

void KeybindingsPage::change(const QKeySequence& key) {
  const Command* c = current();
  if (!c || c->fixed) return;
  const QString why = keybindings::problem(key);
  if (!why.isEmpty()) {
    m_message->setText(why);
    refresh();   // the field shows the shortcut the command still has
    return;
  }
  const QString from = keybindings::assign(m_bindings, c->id, key);
  if (from.isEmpty()) m_message->clear();
  else if (const Keys left = m_bindings.value(from); left.isEmpty())
    m_message->setText(tr("%1 was the shortcut of %2, which now has none.").arg(keybindings::words(key), titleOf(from)));
  else
    m_message->setText(
        tr("%1 was a shortcut of %2, which keeps %3.").arg(keybindings::words(key), titleOf(from), keysText(left)));
  refresh();
}

void KeybindingsPage::useDefault() {
  const Command* c = current();
  if (!c || c->fixed) return;
  QStringList from;
  for (const QKeySequence& key : c->defaults)
    if (const QString other = keybindings::assign(m_bindings, c->id, key); !other.isEmpty()) from << titleOf(other);
  m_bindings[c->id] = c->defaults;
  m_message->setText(from.isEmpty() ? QString() : tr("Taken back from %1.").arg(from.join(", ")));
  refresh();
}

void KeybindingsPage::resetAll() {
  m_bindings = keybindings::defaults();
  m_message->setText(tr("Every command has its default shortcut again. OK keeps this; Cancel doesn't."));
  refresh();
}

void KeybindingsPage::filter(const QString& text) {
  const QString wanted = text.trimmed();
  for (int i = 0; i < m_list->topLevelItemCount(); ++i) {
    QTreeWidgetItem* menu = m_list->topLevelItem(i);
    bool any = false;
    for (int j = 0; j < menu->childCount(); ++j) {
      QTreeWidgetItem* item = menu->child(j);
      QString all = menu->text(0) + ' ' + item->text(0) + ' ' + item->text(1);
      for (const QKeySequence& k : m_bindings.value(item->data(0, kIdRole).toString())) all += ' ' + keybindings::words(k);
      const bool show = wanted.isEmpty() || all.contains(wanted, Qt::CaseInsensitive);
      item->setHidden(!show);
      any |= show;
    }
    menu->setHidden(!any);
  }
}

void KeybindingsPage::save() const {
  // unchanged (or no main window yet, so nothing listed): leave the settings alone
  if (m_bindings != keybindings::load()) keybindings::save(m_bindings);
}
