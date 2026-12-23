// The Registers, Memory and Disassembly docks (see DebugViews.hpp).

#include "DebugViews.hpp"

#include "DebugSession.hpp"
#include "HexView.hpp"
#include "UiStyle.hpp"
#include "UltimateClient.hpp"

#include "c64core/DebugInfo.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QTableWidget>
#include <QTimer>
#include <QUndoStack>
#include <QVBoxLayout>

namespace {

bool isEditable(const QString& name) {
  return name == "PC" || name == "A" || name == "X" || name == "Y" || name == "SP" || name == "FL";
}
}  // namespace

// ---------------------------------------------------------------- registers

RegistersView::RegistersView(DebugSession* session, QWidget* parent) : QWidget(parent), m_session(session) {
  auto* lay = new QVBoxLayout(this);
  lay->setContentsMargins(4, 4, 4, 4);
  m_table = new QTableWidget(0, 2, this);
  m_table->setHorizontalHeaderLabels({tr("Register"), tr("Value")});
  m_table->verticalHeader()->hide();
  m_table->horizontalHeader()->setStretchLastSection(true);
  m_table->setFont(uistyle::monospace());
  m_table->setToolTip(tr("Double-click a value to change it while the program is paused (hex)."));
  m_flags = new QLabel(this);
  m_flags->setFont(uistyle::monospace());
  m_flags->setTextInteractionFlags(Qt::TextSelectableByMouse);
  lay->addWidget(m_table);
  lay->addWidget(m_flags);

  connect(m_table, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
    if (m_filling || item->column() != 1) return;
    const QString name = m_table->item(item->row(), 0)->text();
    QString text = item->text().trimmed();
    if (text.startsWith('$')) text.remove(0, 1);
    bool ok = false;
    const uint value = text.toUInt(&ok, 16);
    const bool wide = name == "PC";
    if (!ok || value > (wide ? 0xffffu : 0xffu)) {
      refresh();   // put the old value back
      return;
    }
    m_session->setRegister(name, static_cast<quint16>(value));
  });
  refresh();
}

void RegistersView::refresh() {
  m_filling = true;
  const auto& regs = m_session->registers();
  const bool paused = m_session->state() == DebugSession::State::Paused;
  m_table->setRowCount(static_cast<int>(regs.size()));
  quint16 flags = 0;
  bool haveFlags = false;
  for (int i = 0; i < regs.size(); ++i) {
    const auto& r = regs[i];
    auto* name = new QTableWidgetItem(r.name);
    name->setFlags(Qt::ItemIsEnabled);
    const int digits = r.bits > 8 ? 4 : 2;
    QString value = "$" + QString::number(r.value, 16).rightJustified(digits, '0').toUpper();
    if (r.name == "LIN" || r.name == "CYC") value += QString("  (%1)").arg(r.value);
    auto* val = new QTableWidgetItem(value);
    Qt::ItemFlags f = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    if (paused && isEditable(r.name)) f |= Qt::ItemIsEditable;
    val->setFlags(f);
    m_table->setItem(i, 0, name);
    m_table->setItem(i, 1, val);
    if (r.name == "FL") {
      flags = r.value;
      haveFlags = true;
    }
  }
  m_table->resizeRowsToContents();
  m_flags->setText(haveFlags
                       ? tr("NV-BDIZC\n%1").arg(QString::fromStdString(c64::vice::formatFlags(static_cast<std::uint8_t>(flags))))
                       : QString());
  m_table->setEnabled(m_session->isActive());
  m_filling = false;
}

// ---------------------------------------------------------------- memory

MemoryView::MemoryView(DebugSession* session, QWidget* parent) : QWidget(parent), m_session(session) {
  auto* lay = new QVBoxLayout(this);
  lay->setContentsMargins(4, 4, 4, 4);
  auto* row = new QHBoxLayout;
  m_address = new QLineEdit("$0400", this);
  m_address->setFont(uistyle::monospace());
  m_address->setToolTip(tr("Start address: $hex, hex, or a label name"));
  m_bank = new QComboBox(this);
  m_bank->setObjectName("comboMemoryBank");
  m_bank->setToolTip(
      tr("Which memory: as the CPU sees it, or another of VICE's banks (RAM under the ROMs, the "
         "C128's VDC memory...)"));
  m_bank->addItem(tr("CPU"), QString());
  auto* go = new QPushButton(tr("Refresh"), this);
  go->setObjectName("buttonMemoryRefresh");
  auto* wp = new QPushButton(tr("Break on Write"), this);
  wp->setObjectName("buttonMemoryWatchpoint");
  wp->setToolTip(tr("Add a watchpoint: stop when the program writes to this address"));
  m_target = new QComboBox(this);
  m_target->setObjectName("comboMemoryTarget");
  m_target->setSizeAdjustPolicy(QComboBox::AdjustToContents);   // "Ultimate" is added later
  m_target->addItem(tr("VICE"), int(Target::Vice));
  m_target->setToolTip(
      tr("Whose memory: VICE's (while paused in the debugger) or the C64 on the Ultimate (any time, "
         "through its web remote)"));
  m_auto = new QCheckBox(tr("Auto"), this);
  m_auto->setObjectName("checkMemoryAutoRefresh");
  m_auto->setToolTip(tr("Read the Ultimate's memory again and again (Preferences > Ultimate sets how often)"));
  m_auto->setVisible(false);
  m_poll = new QTimer(this);
  m_poll->setInterval(500);
  connect(m_poll, &QTimer::timeout, this, [this] {
    if (!m_reading && !m_hex->hasFocus()) refresh();   // don't overwrite what is being typed
  });
  connect(m_auto, &QCheckBox::toggled, this, [this](bool on) {
    if (on && target() == Target::Ultimate) m_poll->start();
    else m_poll->stop();
  });
  row->addWidget(m_target);
  row->addWidget(new QLabel(tr("Address:"), this));
  row->addWidget(m_address, 1);
  // One of these two at a time (see the target box): banks are VICE's, Auto is the Ultimate's.
  row->addWidget(m_bank);
  row->addWidget(m_auto);
  row->addWidget(go);
  row->addWidget(wp);
  connect(wp, &QPushButton::clicked, this, [this] {
    if (!m_address->text().trimmed().isEmpty()) emit watchpointRequested(m_address->text().trimmed());
  });
  lay->addLayout(row);
  m_undo = new QUndoStack(this);
  m_hex = new HexView(this);
  m_hex->setObjectName("memoryHex");
  m_hex->setFixedSize(true);
  m_hex->setUndoStack(m_undo);
  m_hex->setBytesPerRow(16);
  m_hex->setToolTip(
      tr("While paused, type hex digits (or characters in the text column) to change memory. "
         "Cmd+Z undoes a change in the machine too."));
  lay->addWidget(m_hex, 1);
  m_status = new QLabel(tr("Memory is shown while the program is paused in the debugger."), this);
  m_status->setObjectName("memoryStatus");
  m_status->setWordWrap(true);
  lay->addWidget(m_status);
  auto* undo = new QShortcut(QKeySequence::Undo, this, nullptr, nullptr, Qt::WidgetWithChildrenShortcut);
  connect(undo, &QShortcut::activated, m_undo, &QUndoStack::undo);
  auto* redo = new QShortcut(QKeySequence::Redo, this, nullptr, nullptr, Qt::WidgetWithChildrenShortcut);
  connect(redo, &QShortcut::activated, m_undo, &QUndoStack::redo);
  connect(m_hex, &HexView::dataChanged, this, &MemoryView::writeChanges);
  connect(go, &QPushButton::clicked, this, &MemoryView::refresh);
  connect(m_address, &QLineEdit::returnPressed, this, &MemoryView::refresh);
  connect(m_bank, &QComboBox::currentIndexChanged, this, &MemoryView::refresh);
  m_hex->setEnabled(false);
  connect(m_session, &DebugSession::stateChanged, this, [this] {
    if (target() == Target::Vice) m_hex->setEnabled(m_session->state() == DebugSession::State::Paused && !m_shown.isEmpty());
  });
  connect(m_target, &QComboBox::currentIndexChanged, this, [this] {
    const bool u = target() == Target::Ultimate;
    m_bank->setEnabled(!u);
    m_bank->setVisible(!u);
    m_auto->setVisible(u);
    if (!u) m_auto->setChecked(false);
    m_shown.clear();
    m_filling = true;
    m_hex->setData({});
    m_filling = false;
    m_undo->clear();
    m_hex->setEnabled(false);
    m_status->setText(u ? tr("Refresh reads the Ultimate's memory; type to change it (asked once per session).")
                        : tr("Memory is shown while the program is paused in the debugger."));
    if (u) refresh();
    else if (m_auto->isChecked()) m_poll->start();
  });
}

void MemoryView::setUltimate(ultimate::Client* client, std::function<bool()> allowWrites,
                             std::function<const c64::DebugInfo*()> labels) {
  m_ultimate = client;
  m_allowWrites = std::move(allowWrites);
  m_labels = std::move(labels);
  if (m_target->findData(int(Target::Ultimate)) < 0) m_target->addItem(tr("Ultimate"), int(Target::Ultimate));
}

MemoryView::Target MemoryView::target() const { return Target(m_target->currentData().toInt()); }

void MemoryView::setTarget(Target t) {
  const int i = m_target->findData(int(t));
  if (i >= 0) m_target->setCurrentIndex(i);
}

void MemoryView::setPollInterval(int ms) { m_poll->setInterval(ms); }

QString MemoryView::bank() const { return m_bank->currentData().toString(); }

void MemoryView::updateBanks() {
  const QString current = bank();
  const QSignalBlocker block(m_bank);
  m_bank->clear();
  m_bank->addItem(tr("CPU"), QString());
  for (const QString& b : m_session->banks())
    if (b != "cpu" && b != "default") m_bank->addItem(b.toUpper() == "VDC" ? tr("VDC (C128 80 columns)") : b, b);
  const int i = m_bank->findData(current);
  m_bank->setCurrentIndex(i < 0 ? 0 : i);
}

std::optional<quint16> MemoryView::parseAddress() const {
  QString t = m_address->text().trimmed();
  if (t.isEmpty()) return std::nullopt;
  const c64::DebugInfo* info = m_session->debugInfo();
  if (!info && m_labels) info = m_labels();
  if (info)
    if (auto a = info->labelAddress(t.toStdString())) return *a;
  if (t.startsWith('$')) t.remove(0, 1);
  else if (t.startsWith("0x", Qt::CaseInsensitive)) t.remove(0, 2);
  bool ok = false;
  const uint v = t.toUInt(&ok, 16);
  if (!ok || v > 0xffff) return std::nullopt;
  return static_cast<quint16>(v);
}

void MemoryView::refresh() {
  const auto start = parseAddress();
  if (!start) {
    m_status->setText(tr("Not an address or label: %1").arg(m_address->text()));
    return;
  }
  const quint16 s = *start & 0xfff0;
  const quint16 e = static_cast<quint16>(std::min(0xffff, s + 0x1ff));   // 32 rows of 16
  if (target() == Target::Ultimate) {
    if (!m_ultimate) return;
    m_reading = true;
    m_ultimate->readMemory(s, e - s + 1, [this, s](const ultimate::Reply& r) {
      m_reading = false;
      if (target() != Target::Ultimate) return;
      if (!r.ok) {
        m_status->setText(r.error);
        return;
      }
      show(s, r.body);
    });
    return;
  }
  if (m_session->state() != DebugSession::State::Paused) return;
  m_session->readMemory(s, e, [this, s](const QByteArray& bytes) { show(s, bytes); }, bank());
}

void MemoryView::clear() {
  if (target() == Target::Ultimate) {   // the debugger stopped: the Ultimate's view stays
    const QSignalBlocker block(m_bank);
    while (m_bank->count() > 1) m_bank->removeItem(1);
    return;
  }
  m_filling = true;
  m_hex->setData({});
  m_filling = false;
  m_shown.clear();
  m_undo->clear();
  m_hex->setEnabled(false);
  {
    const QSignalBlocker block(m_bank);
    while (m_bank->count() > 1) m_bank->removeItem(1);   // another machine may have others
  }
  m_status->setText(tr("Memory is shown while the program is paused in the debugger."));
}

void MemoryView::show(quint16 start, const QByteArray& bytes) {
  const int cursor = m_hex->cursor();
  const bool sameRange = start == m_start && bytes.size() == m_shown.size();
  if (!sameRange) m_undo->clear();   // undo steps are offsets into what is shown
  m_filling = true;
  m_start = start;
  m_shown = bytes;
  m_hex->setBaseAddress(start);
  m_hex->setData(bytes);
  if (sameRange) m_hex->setCursor(std::min<int>(cursor, static_cast<int>(bytes.size())));
  m_filling = false;
  m_hex->setEnabled(true);
  if (target() == Target::Ultimate)
    m_status->setText(tr("$%1-$%2 on the Ultimate%3. Type to change memory.")
                          .arg(start, 4, 16, QLatin1Char('0'))
                          .arg(start + bytes.size() - 1, 4, 16, QLatin1Char('0'))
                          .arg(m_auto->isChecked() ? tr(", refreshed every %1 ms").arg(m_poll->interval()) : QString()));
  else
    m_status->setText(tr("$%1-$%2%3. Type to change memory while paused.")
                          .arg(start, 4, 16, QLatin1Char('0'))
                          .arg(start + bytes.size() - 1, 4, 16, QLatin1Char('0'))
                          .arg(bank().isEmpty() ? QString() : tr(" in bank %1").arg(bank())));
}

// The hex view changed (typing, paste, undo, redo): write the bytes that differ.
void MemoryView::writeChanges() {
  if (m_filling) return;
  const QByteArray now = m_hex->data();
  if (now.size() != m_shown.size()) return;
  if (target() == Target::Ultimate) {
    if (!m_ultimate || (m_allowWrites && !m_allowWrites())) {
      m_status->setText(tr("Not written to the Ultimate."));
      m_filling = true;
      m_hex->setData(m_shown);   // what the C64 still holds
      m_filling = false;
      m_undo->clear();
      return;
    }
    for (qsizetype i = 0; i < now.size();) {
      if (now[i] == m_shown[i]) {
        ++i;
        continue;
      }
      qsizetype j = i;
      while (j < now.size() && now[j] != m_shown[j]) ++j;
      const auto address = static_cast<quint16>(m_start + i);
      const QByteArray bytes = now.mid(i, j - i);
      m_ultimate->writeMemory(address, bytes, [this, address, bytes](const ultimate::Reply& r) {
        m_status->setText(r.ok ? tr("Wrote %n byte(s) at $%1 on the Ultimate.", nullptr, static_cast<int>(bytes.size()))
                                     .arg(address, 4, 16, QLatin1Char('0'))
                               : r.error);
        if (r.ok) emit memoryWritten();
      });
      i = j;
    }
    m_shown = now;
    return;
  }
  if (m_session->state() != DebugSession::State::Paused) {
    m_status->setText(tr("Memory can only be changed while the program is paused."));
    return;
  }
  for (qsizetype i = 0; i < now.size();) {
    if (now[i] == m_shown[i]) {
      ++i;
      continue;
    }
    qsizetype j = i;
    while (j < now.size() && now[j] != m_shown[j]) ++j;
    const auto address = static_cast<quint16>(m_start + i);
    const QByteArray bytes = now.mid(i, j - i);
    m_session->writeMemory(
        address, bytes,
        [this, address, bytes](bool ok) {
          m_status->setText(
              ok ? tr("Wrote %n byte(s) at $%1.", nullptr, static_cast<int>(bytes.size())).arg(address, 4, 16, QLatin1Char('0'))
                 : tr("VICE did not accept the write at $%1.").arg(address, 4, 16, QLatin1Char('0')));
          if (ok) emit memoryWritten();
        },
        bank());
    i = j;
  }
  m_shown = now;
}
