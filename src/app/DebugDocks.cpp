// The Watches and Breakpoints docks (see DebugDocks.hpp).

#include "DebugDocks.hpp"
#include "ThemeManager.hpp"

#include "GraphicsWidgets.hpp"

#include "c64core/DebugInfo.hpp"
#include "c64core/DebugTools.hpp"
#include "c64core/Disassembler.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <memory>

namespace {

QString qs(const std::string& s) { return QString::fromStdString(s); }
QString hex4(quint16 a) { return QString("$%1").arg(a, 4, 16, QLatin1Char('0')); }

QFont fixedFont() { return QFontDatabase::systemFont(QFontDatabase::FixedFont); }

const QColor kChanged(220, 40, 40);

QPushButton* smallButton(const QString& text, const char* name, QWidget* parent) {
  auto* b = new QPushButton(text, parent);
  b->setObjectName(name);
  b->setAutoDefault(false);
  return b;
}

}  // namespace

// ======================================================================= WatchView

WatchView::WatchView(QWidget* parent) : QWidget(parent) {
  setObjectName("WatchView");
  auto* l = new QVBoxLayout(this);
  l->setContentsMargins(4, 4, 4, 4);
  auto* row = new QHBoxLayout;
  m_input = new QLineEdit(this);
  m_input->setObjectName("watchInput");
  m_input->setPlaceholderText(tr("Label, label+1 or $d020"));
  m_input->setToolTip(tr("Add a watch: a label from the program, a label with an offset or an address"));
  auto* add = smallButton(tr("Add"), "buttonAddWatch", this);
  row->addWidget(m_input, 1);
  row->addWidget(add);
  m_ultimatePoll = new QCheckBox(tr("Poll Ultimate"), this);
  m_ultimatePoll->setObjectName("checkWatchUltimate");
  m_ultimatePoll->setToolTip(
      tr("Read the watches from the C64 on the Ultimate while it runs, as often as Preferences > "
         "Ultimate says (and add them to its watch log, if one is set)"));
  m_ultimatePoll->setVisible(false);
  connect(m_ultimatePoll, &QCheckBox::toggled, this, &WatchView::ultimatePollToggled);
  row->addWidget(m_ultimatePoll);
  l->addLayout(row);
  m_tree = new QTreeWidget(this);
  m_tree->setObjectName("watchList");
  m_tree->setColumnCount(3);
  m_tree->setHeaderLabels({tr("Watch"), tr("Address"), tr("Value")});
  m_tree->setRootIsDecorated(false);
  m_tree->setUniformRowHeights(true);
  m_tree->setFont(fixedFont());
  m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
  m_tree->setToolTip(tr("Right-click a watch for its format, size or a watchpoint; Delete removes it"));
  m_tree->header()->setStretchLastSection(true);
  m_tree->installEventFilter(this);
  l->addWidget(m_tree, 1);
  auto addNow = [this] {
    if (addWatch(m_input->text())) m_input->clear();
  };
  connect(add, &QPushButton::clicked, this, addNow);
  connect(m_input, &QLineEdit::returnPressed, this, addNow);
  connect(m_tree, &QTreeWidget::customContextMenuRequested, this, &WatchView::contextMenu);
}

void WatchView::setUltimateAvailable(bool available) {
  m_ultimatePoll->setVisible(available);
  if (!available) m_ultimatePoll->setChecked(false);
}

void WatchView::setWatches(const std::vector<c64::WatchEntry>& watches) {
  m_watches = watches;
  m_previous = QList<QString>(static_cast<qsizetype>(m_watches.size()));
  m_current = m_previous;
  m_changed = QList<bool>(static_cast<qsizetype>(m_watches.size()), false);
  rebuild();
}

bool WatchView::addWatch(const QString& expression) {
  const QString e = expression.trimmed();
  if (e.isEmpty()) return false;
  for (const auto& w : m_watches)
    if (qs(w.name) == e) return false;
  c64::WatchEntry w;
  w.name = e.toStdString();
  w.sizeInBytes = 1;
  w.displayType = static_cast<std::uint32_t>(c64::WatchFormat::Hex);
  // a literal address is kept as such (literal watches, as imported .c64 projects have them)
  if (auto a = c64::evaluateAddress(w.name, nullptr)) {
    w.address = *a;
    w.literalValue = true;
  }
  m_watches.push_back(w);
  m_previous.append(QString());
  m_current.append(QString());
  m_changed.append(false);
  rebuild();
  emit watchesChanged();
  return true;
}

void WatchView::removeWatch(int row) {
  if (row < 0 || row >= static_cast<int>(m_watches.size())) return;
  m_watches.erase(m_watches.begin() + row);
  m_previous.removeAt(row);
  m_current.removeAt(row);
  m_changed.removeAt(row);
  rebuild();
  emit watchesChanged();
}

void WatchView::setFormat(int row, c64::WatchFormat format) {
  if (row < 0 || row >= static_cast<int>(m_watches.size())) return;
  m_watches[static_cast<std::size_t>(row)].displayType = static_cast<std::uint32_t>(format);
  m_previous[row] = m_current[row] = QString();   // a new format is not a changed value
  m_changed[row] = false;
  emit watchesChanged();
}

void WatchView::setSize(int row, int bytes) {
  if (row < 0 || row >= static_cast<int>(m_watches.size())) return;
  m_watches[static_cast<std::size_t>(row)].sizeInBytes = std::clamp(bytes, 1, 256);
  m_previous[row] = m_current[row] = QString();
  m_changed[row] = false;
  emit watchesChanged();
}

void WatchView::rebuild() {
  m_tree->clear();
  for (std::size_t i = 0; i < m_watches.size(); ++i) {
    const auto& w = m_watches[i];
    auto* item = new QTreeWidgetItem(m_tree);
    QString name = qs(w.name);
    const auto format = static_cast<c64::WatchFormat>(w.displayType);
    QStringList notes;
    if (w.sizeInBytes > 1) notes << tr("%1 bytes").arg(w.sizeInBytes);
    if (format != c64::WatchFormat::Hex) notes << c64::toString(format);
    item->setText(0, name);
    item->setToolTip(0, notes.isEmpty() ? name : name + " (" + notes.join(", ") + ")");
    item->setText(1, w.literalValue ? hex4(static_cast<quint16>(w.address)) : QString());
    const int row = static_cast<int>(i);
    item->setText(2, row < m_current.size() ? m_current[row] : QString());
    if (row < m_changed.size() && m_changed[row]) item->setForeground(2, kChanged);
  }
}

void WatchView::showValue(int row, const QString& address, const QString& value) {
  QTreeWidgetItem* item = m_tree->topLevelItem(row);
  if (!item) return;
  item->setText(1, address);
  item->setText(2, value);
  item->setForeground(2, m_changed[row] ? QBrush(kChanged) : palette().brush(QPalette::Text));
  item->setToolTip(2, m_changed[row] ? tr("Changed since the last stop (was %1)").arg(m_previous[row]) : value);
}

void WatchView::clearValues() {
  ++m_generation;
  for (int i = 0; i < m_current.size(); ++i) {
    m_previous[i] = m_current[i] = QString();
    m_changed[i] = false;
  }
  rebuild();
}

void WatchView::refresh(const MemoryReader& read, const c64::DebugInfo* info) {
  const int generation = ++m_generation;
  for (std::size_t i = 0; i < m_watches.size(); ++i) {
    const int row = static_cast<int>(i);
    const auto& w = m_watches[i];
    std::string error;
    std::optional<std::uint16_t> address = w.literalValue ? std::optional<std::uint16_t>(static_cast<std::uint16_t>(w.address))
                                                          : c64::evaluateAddress(w.name, info, &error);
    if (!address) {
      m_changed[row] = false;
      showValue(row, QString(), tr("(%1)").arg(qs(error)));
      continue;
    }
    const int n = c64::watchByteCount(w);
    const quint16 end = static_cast<quint16>(std::min(0xffff, *address + n - 1));
    const QString where = hex4(*address);
    read(*address, end, [this, row, generation, where](const QByteArray& bytes) {
      if (generation != m_generation || row >= static_cast<int>(m_watches.size())) return;
      const c64::Bytes b(bytes.begin(), bytes.end());
      const QString value = qs(c64::formatWatchValue(m_watches[static_cast<std::size_t>(row)], b));
      m_previous[row] = m_current[row];
      m_current[row] = value;
      m_changed[row] = !m_previous[row].isEmpty() && m_previous[row] != value;
      showValue(row, where, value);
    });
  }
}

QString WatchView::valueText(int row) const {
  QTreeWidgetItem* item = m_tree->topLevelItem(row);
  return item ? item->text(2) : QString();
}

bool WatchView::valueChanged(int row) const { return row >= 0 && row < m_changed.size() && m_changed[row]; }

bool WatchView::eventFilter(QObject* watched, QEvent* event) {
  if (watched == m_tree && event->type() == QEvent::KeyPress) {
    const auto* k = static_cast<QKeyEvent*>(event);
    if ((k->key() == Qt::Key_Delete || k->key() == Qt::Key_Backspace) && m_tree->currentItem()) {
      removeWatch(m_tree->indexOfTopLevelItem(m_tree->currentItem()));
      return true;
    }
  }
  return QWidget::eventFilter(watched, event);
}

void WatchView::contextMenu(const QPoint& pos) {
  QTreeWidgetItem* item = m_tree->itemAt(pos);
  if (!item) return;
  const int row = m_tree->indexOfTopLevelItem(item);
  const auto& w = m_watches[static_cast<std::size_t>(row)];
  QMenu menu(this);
  QMenu* format = menu.addMenu(tr("Show As"));
  for (auto f : {c64::WatchFormat::Hex, c64::WatchFormat::Decimal, c64::WatchFormat::Signed, c64::WatchFormat::Binary,
                 c64::WatchFormat::Petscii, c64::WatchFormat::ScreenCode}) {
    QAction* a = format->addAction(c64::toString(f), this, [this, row, f] { setFormat(row, f); });
    a->setCheckable(true);
    a->setChecked(w.displayType == static_cast<std::uint32_t>(f));
  }
  QMenu* size = menu.addMenu(tr("Size"));
  for (const auto& [label, n] : {std::pair{tr("Byte"), 1}, std::pair{tr("Word (2 bytes)"), 2}, std::pair{tr("8 bytes"), 8},
                                 std::pair{tr("16 bytes"), 16}}) {
    QAction* a = size->addAction(label, this, [this, row, n] { setSize(row, n); });
    a->setCheckable(true);
    a->setChecked(w.sizeInBytes == n);
  }
  size->addAction(tr("Other…"), this, [this, row] {
    bool ok = false;
    const int n = QInputDialog::getInt(this, tr("Watch size"), tr("Bytes:"), m_watches[static_cast<std::size_t>(row)].sizeInBytes,
                                       1, 256, 1, &ok);
    if (ok) setSize(row, n);
  });
  QAction* be = menu.addAction(tr("Big Endian Word"), this, [this, row] {
    auto& x = m_watches[static_cast<std::size_t>(row)];
    x.bigEndian = !x.bigEndian;
    emit watchesChanged();
  });
  be->setCheckable(true);
  be->setChecked(w.bigEndian);
  menu.addSeparator();
  const QString expr = qs(w.name);
  const int length = c64::watchByteCount(w);
  menu.addAction(tr("Break on Write"), this, [this, expr, length] { emit watchpointRequested(expr, length, false, true); });
  menu.addAction(tr("Break on Read"), this, [this, expr, length] { emit watchpointRequested(expr, length, true, false); });
  menu.addSeparator();
  menu.addAction(tr("Remove"), this, [this, row] { removeWatch(row); });
  menu.exec(m_tree->viewport()->mapToGlobal(pos));
}

// ======================================================================= BreakpointDialog

BreakpointDialog::BreakpointDialog(const QString& location, const DebugSession::Breakpoint& bp, const c64::DebugInfo* info,
                                   QWidget* parent)
    : QDialog(parent), m_info(info), m_bp(bp), m_location(location) {
  setWindowTitle(tr("Breakpoint"));
  build(false);
}

BreakpointDialog::BreakpointDialog(const DebugSession::Watchpoint& wp, const c64::DebugInfo* info, QWidget* parent)
    : QDialog(parent), m_info(info), m_wp(wp), m_isWatchpoint(true) {
  setWindowTitle(tr("Watchpoint"));
  build(true);
}

void BreakpointDialog::build(bool watchpoint) {
  setObjectName("BreakpointDialog");
  auto* l = new QVBoxLayout(this);
  auto* form = new QFormLayout;
  if (watchpoint) {
    m_expression = new QLineEdit(QString(m_wp.expression), this);
    m_expression->setObjectName("watchpointAddress");
    m_expression->setPlaceholderText(tr("$d020, a label or label+offset"));
    form->addRow(tr("Address:"), m_expression);
    m_length = new QSpinBox(this);
    m_length->setObjectName("watchpointLength");
    m_length->setRange(1, 0x10000);
    m_length->setValue(m_wp.length);
    m_length->setSuffix(tr(" bytes"));
    form->addRow(tr("Length:"), m_length);
    auto* rw = new QHBoxLayout;
    m_read = new QCheckBox(tr("Read"), this);
    m_read->setObjectName("watchpointRead");
    m_read->setChecked(m_wp.onLoad);
    m_write = new QCheckBox(tr("Write"), this);
    m_write->setObjectName("watchpointWrite");
    m_write->setChecked(m_wp.onStore);
    rw->addWidget(m_read);
    rw->addWidget(m_write);
    rw->addStretch();
    form->addRow(tr("Stop on:"), rw);
  } else {
    auto* where = new QLabel(m_location, this);
    where->setObjectName("breakpointLocation");
    form->addRow(tr("Location:"), where);
  }
  m_enabled = new QCheckBox(tr("Enabled"), this);
  m_enabled->setObjectName("breakpointEnabled");
  m_enabled->setChecked(watchpoint ? m_wp.enabled : m_bp.enabled);
  form->addRow(QString(), m_enabled);
  m_condition = new QLineEdit(watchpoint ? m_wp.condition : m_bp.condition, this);
  m_condition->setObjectName("breakpointCondition");
  m_condition->setPlaceholderText(tr("Always stop (e.g. counter == 5, A >= $10)"));
  m_condition->setToolTip(
      tr("Stops only when this is true. Registers A X Y SP PC FL, labels (their memory), "
         "== != < > <= >=, && ||. Numbers are decimal unless written $hex or %binary."));
  form->addRow(tr("Condition:"), m_condition);

  // the helper: builds "left op value" and adds it to the condition
  auto* helper = new QHBoxLayout;
  m_left = new QComboBox(this);
  m_left->setObjectName("helperLeft");
  m_left->addItems({"A", "X", "Y", "SP", tr("Memory at")});
  m_address = new QLineEdit(this);
  m_address->setObjectName("helperAddress");
  m_address->setPlaceholderText(tr("label or $addr"));
  m_address->setEnabled(false);
  m_op = new QComboBox(this);
  m_op->setObjectName("helperOp");
  for (auto op : {c64::CompareOp::Equal, c64::CompareOp::NotEqual, c64::CompareOp::Less, c64::CompareOp::Greater,
                  c64::CompareOp::LessEqual, c64::CompareOp::GreaterEqual})
    m_op->addItem(c64::toString(op), static_cast<int>(op));
  m_value = new QLineEdit(this);
  m_value->setObjectName("helperValue");
  m_value->setPlaceholderText(tr("5 or $05"));
  m_value->setMaximumWidth(80);
  m_insert = smallButton(tr("Add"), "helperInsert", this);
  m_insert->setToolTip(tr("Add this comparison to the condition (joined with &&)"));
  helper->addWidget(m_left);
  helper->addWidget(m_address, 1);
  helper->addWidget(m_op);
  helper->addWidget(m_value);
  helper->addWidget(m_insert);
  form->addRow(tr("Build:"), helper);
  if (!watchpoint) {
    m_ignore = new QSpinBox(this);
    m_ignore->setObjectName("breakpointIgnore");
    m_ignore->setRange(0, 1000000);
    m_ignore->setValue(m_bp.ignoreCount);
    m_ignore->setToolTip(tr("Let this many hits pass before stopping"));
    form->addRow(tr("Ignore first:"), m_ignore);
  }
  l->addLayout(form);
  m_problem = new QLabel(this);
  m_problem->setObjectName("breakpointProblem");
  m_problem->setWordWrap(true);
  m_problem->setStyleSheet(QStringLiteral("color: %1").arg(ThemeManager::instance().errorText().name()));
  // room for the message whether or not there is one: the dialog does not jump
  m_problem->setMinimumHeight(2 * m_problem->fontMetrics().lineSpacing());
  l->addWidget(m_problem);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  m_ok = buttons->button(QDialogButtonBox::Ok);
  l->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(m_left, &QComboBox::currentIndexChanged, this, [this](int i) { m_address->setEnabled(i == 4); });
  connect(m_insert, &QPushButton::clicked, this, &BreakpointDialog::insertFromHelper);
  connect(m_condition, &QLineEdit::textChanged, this, &BreakpointDialog::validate);
  if (m_expression) connect(m_expression, &QLineEdit::textChanged, this, &BreakpointDialog::validate);
  if (m_read) connect(m_read, &QCheckBox::toggled, this, &BreakpointDialog::validate);
  if (m_write) connect(m_write, &QCheckBox::toggled, this, &BreakpointDialog::validate);
  setMinimumWidth(460);
  validate();
}

void BreakpointDialog::insertFromHelper() {
  QString left = m_left->currentIndex() == 4 ? m_address->text().trimmed() : m_left->currentText();
  if (left.isEmpty()) {
    m_problem->setText(tr("Enter the memory address or label to compare."));
    return;
  }
  if (m_left->currentIndex() == 4 && !left.startsWith('@')) left = "@" + left;
  const std::string v = m_value->text().trimmed().toStdString();
  std::optional<std::uint16_t> value = c64::evaluateAddress(v, nullptr);
  if (!value) {
    m_problem->setText(tr("Enter a number for the value (5, $05 or %101)."));
    return;
  }
  const QString part =
      qs(c64::buildCondition(left.toStdString(), static_cast<c64::CompareOp>(m_op->currentData().toInt()), *value));
  const QString now = m_condition->text().trimmed();
  m_condition->setText(now.isEmpty() ? part : now + " && " + part);
}

void BreakpointDialog::validate() {
  QString problem;
  if (m_isWatchpoint) {
    std::string error;
    if (!c64::evaluateAddress(m_expression->text().toStdString(), m_info, &error))
      problem = m_info || m_expression->text().trimmed().isEmpty() || error.find("label") == std::string::npos
                    ? tr("Address: %1").arg(qs(error))
                    : QString();   // a label: checked when debugging starts
    if (problem.isEmpty() && !m_read->isChecked() && !m_write->isChecked()) problem = tr("Choose read, write or both.");
  }
  const QString cond = m_condition->text().trimmed();
  if (problem.isEmpty() && !cond.isEmpty()) {
    std::string error;
    if (!c64::toViceCondition(cond.toStdString(), m_info, &error)) {
      const bool labelWithoutInfo = !m_info && error.find("unknown label") != std::string::npos;
      problem = labelWithoutInfo ? QString() : tr("Condition: %1").arg(qs(error));
    }
  }
  m_problem->setText(problem);
  m_ok->setEnabled(problem.isEmpty());
}

DebugSession::Breakpoint BreakpointDialog::breakpoint() const {
  DebugSession::Breakpoint b = m_bp;
  b.enabled = m_enabled->isChecked();
  b.condition = m_condition->text().trimmed();
  if (m_ignore) b.ignoreCount = m_ignore->value();
  return b;
}

DebugSession::Watchpoint BreakpointDialog::watchpoint() const {
  DebugSession::Watchpoint w = m_wp;
  if (m_expression) w.expression = m_expression->text().trimmed();
  if (m_length) w.length = m_length->value();
  if (m_read) w.onLoad = m_read->isChecked();
  if (m_write) w.onStore = m_write->isChecked();
  w.enabled = m_enabled->isChecked();
  w.condition = m_condition->text().trimmed();
  return w;
}

// ======================================================================= BreakpointsView

BreakpointsView::BreakpointsView(QWidget* parent) : QWidget(parent) {
  setObjectName("BreakpointsView");
  auto* l = new QVBoxLayout(this);
  l->setContentsMargins(4, 4, 4, 4);
  auto* row = new gfx::ToolRow(this);   // wraps instead of hiding buttons in narrow docks
  auto* addWp = smallButton(tr("Add Watchpoint…"), "buttonAddWatchpoint", this);
  m_rasterButton = smallButton(tr("Break at Raster Line…"), "buttonAddRasterBreakpoint", this);
  m_rasterButton->setToolTip(tr("Stop when the raster beam reaches a screen line (each frame)"));
  connect(m_rasterButton, &QPushButton::clicked, this, &BreakpointsView::addRasterBreakpoint);
  auto* edit = smallButton(tr("Edit…"), "buttonEditBreakpoint", this);
  auto* del = smallButton(tr("Delete"), "buttonDeleteBreakpoint", this);
  auto* delAll = smallButton(tr("Delete All"), "buttonDeleteAllBreakpoints", this);
  addWp->setToolTip(tr("Stop when the program reads or writes an address"));
  edit->setToolTip(tr("Condition, ignore count, enabled (or double-click a row)"));
  for (auto* b : {addWp, m_rasterButton, edit, del, delAll}) row->addWidget(b);
  l->addWidget(row);
  m_tree = new QTreeWidget(this);
  m_tree->setObjectName("breakpointList");
  m_tree->setColumnCount(ColCount);
  m_tree->setHeaderLabels({tr("On"), tr("Location"), tr("Condition"), tr("Ignore"), tr("Hits")});
  m_tree->setRootIsDecorated(false);
  m_tree->setUniformRowHeights(true);
  m_tree->header()->setSectionResizeMode(ColEnabled, QHeaderView::ResizeToContents);
  m_tree->header()->setSectionResizeMode(ColLocation, QHeaderView::Stretch);
  m_tree->header()->setSectionResizeMode(ColCondition, QHeaderView::Stretch);
  m_tree->header()->setSectionResizeMode(ColIgnore, QHeaderView::ResizeToContents);
  m_tree->header()->setSectionResizeMode(ColHits, QHeaderView::ResizeToContents);
  m_tree->header()->setStretchLastSection(false);
  m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
  l->addWidget(m_tree, 1);
  connect(m_tree, &QTreeWidget::itemChanged, this, &BreakpointsView::onItemChanged);
  connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, int column) {
    const int r = m_tree->indexOfTopLevelItem(item);
    if (column == ColLocation) {
      const Row row = rowAt(r);
      if (!row.watchpoint && !m_breakpoints[row.index].file.isEmpty()) {
        emit showSource(m_breakpoints[row.index].file, m_breakpoints[row.index].line);
        return;
      }
    }
    if (column != ColEnabled) editRow(r);
  });
  // Edit and Delete act on the selected row: off while there is none
  auto updateButtons = [this, edit, del, delAll] {
    const bool selected = m_tree->currentItem() && m_tree->currentItem()->isSelected();
    edit->setEnabled(selected);
    del->setEnabled(selected);
    delAll->setEnabled(m_tree->topLevelItemCount() > 0);
  };
  connect(m_tree, &QTreeWidget::itemSelectionChanged, this, updateButtons);
  connect(m_tree->model(), &QAbstractItemModel::rowsInserted, this, updateButtons);
  connect(m_tree->model(), &QAbstractItemModel::rowsRemoved, this, updateButtons);
  updateButtons();
  connect(addWp, &QPushButton::clicked, this, &BreakpointsView::addWatchpoint);
  connect(edit, &QPushButton::clicked, this, [this] {
    if (m_tree->currentItem()) editRow(m_tree->indexOfTopLevelItem(m_tree->currentItem()));
  });
  connect(del, &QPushButton::clicked, this, &BreakpointsView::removeSelected);
  connect(delAll, &QPushButton::clicked, this, &BreakpointsView::removeAllRequested);
}

void BreakpointsView::setItems(const QList<DebugSession::Breakpoint>& breakpoints,
                               const QList<DebugSession::Watchpoint>& watchpoints, const QMap<QString, int>& hits,
                               const QMap<QString, QString>& errors, const QMap<QString, QList<int>>& unresolved,
                               const QString& baseDir) {
  const int current = m_tree->currentItem() ? m_tree->indexOfTopLevelItem(m_tree->currentItem()) : -1;
  m_filling = true;
  m_breakpoints = breakpoints;
  m_watchpoints = watchpoints;
  m_rows.clear();
  m_tree->clear();
  auto addRow = [&](bool wp, int index, bool enabled, const QString& location, const QString& condition, int ignore,
                    const QString& key, const QString& problem) {
    auto* item = new QTreeWidgetItem(m_tree);
    item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    item->setCheckState(ColEnabled, enabled ? Qt::Checked : Qt::Unchecked);
    item->setText(ColLocation, location);
    item->setText(ColCondition, condition);
    item->setText(ColIgnore, ignore > 0 ? QString::number(ignore) : QString());
    item->setText(ColHits, QString::number(hits.value(key)));
    item->setTextAlignment(ColIgnore, Qt::AlignRight | Qt::AlignVCenter);
    item->setTextAlignment(ColHits, Qt::AlignRight | Qt::AlignVCenter);
    if (!problem.isEmpty()) {
      for (int c = ColLocation; c < ColCount; ++c) item->setToolTip(c, problem);
      item->setForeground(ColLocation, kChanged);
      item->setForeground(ColCondition, kChanged);
    }
    m_rows.append({wp, index});
  };
  for (int i = 0; i < breakpoints.size(); ++i) {
    const auto& b = breakpoints[i];
    QString location;
    QString problem = errors.value(b.key());
    if (b.isRaster()) {
      location = tr("Raster line %1 ($%2)").arg(b.rasterLine).arg(b.rasterLine, 3, 16, QLatin1Char('0'));
    } else if (b.file.isEmpty()) {
      location = hex4(static_cast<quint16>(b.address));
    } else {
      const QString rel = baseDir.isEmpty() ? QFileInfo(b.file).fileName() : QDir(baseDir).relativeFilePath(b.file);
      location = QString("%1:%2").arg(rel).arg(b.line);
      if (unresolved.value(b.file).contains(b.line) && problem.isEmpty()) problem = tr("No code on or after this line");
    }
    addRow(false, i, b.enabled, location, b.condition, b.ignoreCount, b.key(), problem);
  }
  for (int i = 0; i < watchpoints.size(); ++i) {
    const auto& w = watchpoints[i];
    QStringList ops;
    if (w.onLoad) ops << tr("read");
    if (w.onStore) ops << tr("write");
    QString location = w.expression;
    if (w.length > 1) location += QString(" (%1 bytes)").arg(w.length);
    location += " · " + ops.join("/");
    addRow(true, i, w.enabled, location, w.condition, 0, w.key(), errors.value(w.key()));
  }
  if (current >= 0 && current < m_tree->topLevelItemCount()) m_tree->setCurrentItem(m_tree->topLevelItem(current));
  m_filling = false;
  emit m_tree->itemSelectionChanged();   // the buttons follow the rows that are left
}

int BreakpointsView::rowCount() const { return static_cast<int>(m_rows.size()); }

BreakpointsView::Row BreakpointsView::rowAt(int row) const { return row >= 0 && row < m_rows.size() ? m_rows[row] : Row{}; }

void BreakpointsView::onItemChanged(QTreeWidgetItem* item, int column) {
  if (m_filling || column != ColEnabled) return;
  const Row row = rowAt(m_tree->indexOfTopLevelItem(item));
  const bool on = item->checkState(ColEnabled) == Qt::Checked;
  if (row.watchpoint) {
    auto w = m_watchpoints[row.index];
    w.enabled = on;
    emit watchpointEdited(row.index, w);
  } else {
    auto b = m_breakpoints[row.index];
    const QString key = b.key();
    b.enabled = on;
    emit breakpointEdited(key, b);
  }
}

void BreakpointsView::editRow(int r) {
  if (r < 0 || r >= m_rows.size()) return;
  const Row row = m_rows[r];
  if (row.watchpoint) {
    BreakpointDialog dlg(m_watchpoints[row.index], m_info, this);
    if (dlg.exec() == QDialog::Accepted) emit watchpointEdited(row.index, dlg.watchpoint());
  } else {
    const auto b = m_breakpoints[row.index];
    BreakpointDialog dlg(m_tree->topLevelItem(r)->text(ColLocation), b, m_info, this);
    if (dlg.exec() == QDialog::Accepted) emit breakpointEdited(b.key(), dlg.breakpoint());
  }
}

void BreakpointsView::removeSelected() {
  QTreeWidgetItem* item = m_tree->currentItem();
  if (!item) return;
  const Row row = rowAt(m_tree->indexOfTopLevelItem(item));
  if (row.watchpoint) emit watchpointRemoved(row.index);
  else emit breakpointRemoved(m_breakpoints[row.index].key());
}

void BreakpointsView::addWatchpoint() {
  DebugSession::Watchpoint w;
  w.expression = "$d020";
  BreakpointDialog dlg(w, m_info, this);
  if (dlg.exec() == QDialog::Accepted) emit watchpointAdded(dlg.watchpoint());
}

void BreakpointsView::addRasterBreakpoint() {
  QInputDialog dlg(this);
  dlg.setObjectName("rasterLineDialog");
  dlg.setWindowTitle(tr("Break at Raster Line"));
  dlg.setLabelText(
      tr("Stop each frame when the raster beam reaches line (0-311 on a PAL C64, 0-261 on NTSC; "
         "the screen's first text row is line 51):"));
  dlg.setInputMode(QInputDialog::IntInput);
  dlg.setIntRange(0, 511);
  dlg.setIntValue(51);
  if (dlg.exec() == QDialog::Accepted) emit rasterBreakpointRequested(dlg.intValue(), QString());
}

void BreakpointsView::setRasterAvailable(bool on) {
  m_rasterButton->setEnabled(on);
  m_rasterButton->setToolTip(on ? tr("Stop when the raster beam reaches a screen line (each frame)")
                                : tr("This machine's video chip has no raster line VICE can break on"));
}

// ======================================================================= DisassemblyView

namespace {
constexpr int kBefore = 0x30;    // bytes read before the target
constexpr int kAfter = 0x90;     // bytes read after it
}  // namespace

DisassemblyView::DisassemblyView(QWidget* parent) : QWidget(parent) {
  setObjectName("DisassemblyView");
  auto* l = new QVBoxLayout(this);
  l->setContentsMargins(4, 4, 4, 4);
  auto* row = new QHBoxLayout;
  m_goTo = new QLineEdit(this);
  m_goTo->setObjectName("disassemblyGoTo");
  m_goTo->setPlaceholderText(tr("Go to address or label"));
  auto* go = smallButton(tr("Go"), "buttonDisassemblyGo", this);
  auto* pc = smallButton(tr("PC"), "buttonDisassemblyPc", this);
  pc->setToolTip(tr("Back to the current instruction"));
  auto* up = new QToolButton(this);
  up->setObjectName("buttonDisassemblyUp");
  up->setText("▲");
  up->setToolTip(tr("Earlier code"));
  auto* down = new QToolButton(this);
  down->setObjectName("buttonDisassemblyDown");
  down->setText("▼");
  down->setToolTip(tr("Later code"));
  row->addWidget(m_goTo, 1);
  row->addWidget(go);
  row->addWidget(pc);
  row->addWidget(up);
  row->addWidget(down);
  l->addLayout(row);
  m_problem = new QLabel(this);
  m_problem->setObjectName("disassemblyProblem");
  m_problem->setStyleSheet(QStringLiteral("color: %1").arg(ThemeManager::instance().errorText().name()));
  m_problem->setFixedHeight(m_problem->fontMetrics().lineSpacing() + 2);   // always there: nothing moves
  l->addWidget(m_problem);
  m_tree = new QTreeWidget(this);
  m_tree->setObjectName("disassemblyList");
  m_tree->setColumnCount(ColCount);
  m_tree->setHeaderLabels({QString(), tr("Address"), tr("Bytes"), tr("Instruction"), tr("Label / source")});
  m_tree->setRootIsDecorated(false);
  m_tree->setUniformRowHeights(true);
  m_tree->setFont(fixedFont());
  m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
  m_tree->setToolTip(
      tr("Click the left column to set a breakpoint; double-click a line to see its source; "
         "right-click for Run to Here"));
  m_tree->header()->setSectionResizeMode(ColMargin, QHeaderView::Fixed);
  m_tree->header()->resizeSection(ColMargin, 34);
  m_tree->header()->setStretchLastSection(true);
  l->addWidget(m_tree, 1);
  connect(go, &QPushButton::clicked, this, &DisassemblyView::onGoTo);
  connect(m_goTo, &QLineEdit::returnPressed, this, &DisassemblyView::onGoTo);
  connect(pc, &QPushButton::clicked, this, &DisassemblyView::followPcRequested);
  connect(up, &QToolButton::clicked, this,
          [this] { emit goToRequested(static_cast<quint16>(std::max(0, firstAddress() - 0x40))); });
  connect(down, &QToolButton::clicked, this, [this] { emit goToRequested(lastAddress()); });
  connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int column) {
    if (column == ColMargin) emit toggleBreakpointRequested(addressOfRow(m_tree->indexOfTopLevelItem(item)));
  });
  connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, int column) {
    if (column != ColMargin) emit showSourceRequested(addressOfRow(m_tree->indexOfTopLevelItem(item)));
  });
  connect(m_tree, &QTreeWidget::customContextMenuRequested, this, &DisassemblyView::contextMenu);
}

void DisassemblyView::onGoTo() {
  std::string error;
  const auto a = c64::evaluateAddress(m_goTo->text().toStdString(), m_info, &error);
  if (!a) {
    m_problem->setText(qs(error));
    return;
  }
  m_problem->clear();
  emit goToRequested(*a);
}

void DisassemblyView::showAround(quint16 address, quint16 pc, const MemoryReader& read, const c64::DebugInfo* info) {
  const int generation = ++m_generation;
  const quint16 start = static_cast<quint16>(std::max(0, address - kBefore));
  const quint16 end = static_cast<quint16>(std::min(0xffff, address + kAfter));
  read(start, end, [this, generation, start, address, pc, info](const QByteArray& bytes) {
    if (generation != m_generation) return;
    showMemory(start, bytes, address, pc, info);
  });
}

void DisassemblyView::showMemory(quint16 memStart, const QByteArray& memory, quint16 address, quint16 pc,
                                 const c64::DebugInfo* info) {
  m_pc = pc;
  m_target = address;
  m_info = info;
  const c64::Bytes mem(memory.begin(), memory.end());
  const quint16 from = c64::disassemblyStart(mem, memStart, address, kBefore - 8, info);
  m_tree->clear();
  m_addresses.clear();
  std::uint32_t at = from;
  QTreeWidgetItem* targetItem = nullptr;
  while (at < memStart + mem.size()) {
    const std::size_t off = at - memStart;
    const auto ins = c64::disassemble(mem.data() + off, mem.size() - off, static_cast<std::uint16_t>(at));
    if (off + static_cast<std::size_t>(ins.length) > mem.size()) break;   // cut off by the end of what was read
    auto* item = new QTreeWidgetItem(m_tree);
    QStringList bytes;
    for (int i = 0; i < ins.length && off + static_cast<std::size_t>(i) < mem.size(); ++i)
      bytes << QString("%1").arg(mem[off + static_cast<std::size_t>(i)], 2, 16, QLatin1Char('0'));
    item->setText(ColAddress, hex4(static_cast<quint16>(at)));
    item->setText(ColBytes, bytes.join(' '));
    item->setText(ColInstruction, qs(ins.text));
    QStringList where;
    if (info) {
      for (const auto& label : info->labelsAt(static_cast<std::uint16_t>(at))) where << qs(label) + ":";
      if (auto loc = info->locationFor(static_cast<std::uint16_t>(at)); loc && !qs(loc->file).startsWith("KickAss.jar:"))
        where << QString("%1:%2").arg(QFileInfo(qs(loc->file)).fileName()).arg(loc->line);
    }
    item->setText(ColWhere, where.join("  "));
    m_addresses.append(static_cast<quint16>(at));
    if (at == address) targetItem = item;
    at += static_cast<std::uint32_t>(ins.length);
    if (at > 0xffff) break;
  }
  paintMarks();
  if (targetItem) m_tree->scrollToItem(targetItem, QAbstractItemView::PositionAtCenter);
}

void DisassemblyView::paintMarks() {
  const QColor pcBack(255, 214, 0, 110);
  for (int r = 0; r < m_tree->topLevelItemCount(); ++r) {
    QTreeWidgetItem* item = m_tree->topLevelItem(r);
    const quint16 a = m_addresses[r];
    QString mark;
    if (m_breakpoints.contains(a)) mark += "●";
    if (a == m_pc) mark += "▶";
    item->setText(ColMargin, mark);
    item->setForeground(ColMargin, m_breakpoints.contains(a) ? ThemeManager::instance().errorText()
                                                             : ThemeManager::instance().warningText());
    for (int c = 0; c < ColCount; ++c) item->setBackground(c, a == m_pc ? QBrush(pcBack) : QBrush());
  }
}

void DisassemblyView::setBreakpointAddresses(const QSet<quint16>& addresses) {
  m_breakpoints = addresses;
  paintMarks();
}

void DisassemblyView::clear() {
  ++m_generation;
  m_tree->clear();
  m_addresses.clear();
  m_problem->clear();
}

int DisassemblyView::rowOfAddress(quint16 address) const { return static_cast<int>(m_addresses.indexOf(address)); }
quint16 DisassemblyView::addressOfRow(int row) const { return row >= 0 && row < m_addresses.size() ? m_addresses[row] : 0; }
quint16 DisassemblyView::firstAddress() const { return m_addresses.isEmpty() ? m_target : m_addresses.first(); }
quint16 DisassemblyView::lastAddress() const { return m_addresses.isEmpty() ? m_target : m_addresses.last(); }

void DisassemblyView::contextMenu(const QPoint& pos) {
  QTreeWidgetItem* item = m_tree->itemAt(pos);
  if (!item) return;
  const quint16 a = addressOfRow(m_tree->indexOfTopLevelItem(item));
  QMenu menu(this);
  menu.addAction(tr("Run to Here"), this, [this, a] { emit runToRequested(a); });
  menu.addAction(tr("Toggle Breakpoint"), this, [this, a] { emit toggleBreakpointRequested(a); });
  menu.addAction(tr("Go to Source"), this, [this, a] { emit showSourceRequested(a); });
  menu.exec(m_tree->viewport()->mapToGlobal(pos));
}
