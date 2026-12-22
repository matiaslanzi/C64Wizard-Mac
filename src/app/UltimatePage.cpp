// Preferences > Ultimate (see UltimatePage.hpp).

#include "UltimatePage.hpp"

#include "HelpWindow.hpp"
#include "UltimateClient.hpp"
#include "UltimateSettings.hpp"

#include <QComboBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>

UltimatePage::UltimatePage(QWidget* parent) : QWidget(parent), m_client(new ultimate::Client(this)) {
  const auto st = ultimate::Settings::load();
  auto* form = new QFormLayout(this);
  auto* intro = new QLabel(tr("<p>Run your programs on a real C64: an <b>Ultimate 64</b>, <b>Commodore 64 Ultimate</b> or "
                              "<b>1541 Ultimate-II+</b> with firmware 3.11 or newer, through its web remote (REST API). On "
                              "the Ultimate, turn on remote control in its network settings and note its IP address.</p>"),
                           this);
  intro->setWordWrap(true);
  form->addRow(intro);
  m_host = new QLineEdit(st.host, this);
  m_host->setObjectName("editUltimateHost");
  m_host->setPlaceholderText(tr("192.168.1.64 or http://ultimate.local:80"));
  m_host->setToolTip(tr("IP address or name, with http:// and :port if they aren't the usual ones"));
  auto* find = new QPushButton(tr("Find"), this);
  find->setObjectName("buttonUltimateFind");
  find->setToolTip(tr("Try ultimate.local and the other usual names (no network scan)"));
  auto* hostRow = new QHBoxLayout;
  hostRow->addWidget(m_host, 1);
  hostRow->addWidget(find);
  form->addRow(tr("Address:"), hostRow);
  m_password = new QLineEdit(ultimate::password(st.host), this);
  m_password->setObjectName("editUltimatePassword");
  m_password->setEchoMode(QLineEdit::Password);
  m_password->setPlaceholderText(tr("only if a network password is set on the Ultimate"));
  form->addRow(tr("Network password:"), m_password);
  auto* store = new QLabel(ultimate::passwordStoreNote(), this);
  store->setObjectName("labelUltimatePasswordStore");
  form->addRow(QString(), store);
  auto* test = new QPushButton(tr("Test Connection"), this);
  test->setObjectName("buttonUltimateTestConnection");
  m_result = new QLabel(st.deviceName.isEmpty() ? tr("Not tested yet.") : tr("Last found: %1").arg(st.deviceName), this);
  m_result->setObjectName("labelUltimateResult");
  m_result->setWordWrap(true);
  m_result->setTextInteractionFlags(Qt::TextSelectableByMouse);
  auto* howTo = new QPushButton(tr("How to Connect…"), this);
  howTo->setObjectName("buttonUltimateHelp");
  howTo->setToolTip(tr("Step-by-step help: network, remote control, address and password"));
  connect(howTo, &QPushButton::clicked, this, [this] {
    // the help window must belong to this (modal) dialog to be usable while it is open
    if (auto* h = help::HelpWindow::instance(); h && h->parentWidget() != window()) delete h;
    help::HelpWindow::showHelp(window(), "ultimate-connect");
  });
  auto* testRow = new QHBoxLayout;
  testRow->addWidget(test);
  testRow->addWidget(m_result, 1);
  testRow->addWidget(howTo);
  form->addRow(QString(), testRow);
  m_diskAction = new QComboBox(this);
  m_diskAction->setObjectName("comboUltimateDiskAction");
  m_diskAction->addItem(tr("Mount it and run its first program"), int(ultimate::DiskAction::MountAndRun));
  m_diskAction->addItem(tr("Only mount it"), int(ultimate::DiskAction::MountOnly));
  m_diskAction->setCurrentIndex(m_diskAction->findData(int(st.diskAction)));
  m_drive = new QComboBox(this);
  m_drive->setObjectName("comboUltimateDrive");
  m_drive->addItem(tr("Drive A"), "a");
  m_drive->addItem(tr("Drive B"), "b");
  m_drive->setCurrentIndex(st.drive == 'b' ? 1 : 0);
  auto* diskRow = new QHBoxLayout;
  diskRow->addWidget(m_diskAction);
  diskRow->addWidget(new QLabel(tr("on"), this));
  diskRow->addWidget(m_drive);
  diskRow->addStretch(1);
  form->addRow(tr("Disk builds:"), diskRow);
  auto spin = [this](const char* name, int lo, int hi, int value, const QString& suffix) {
    auto* sp = new QSpinBox(this);
    sp->setObjectName(name);
    sp->setRange(lo, hi);
    sp->setValue(value);
    sp->setSuffix(suffix);
    return sp;
  };
  m_timeout = spin("spinUltimateTimeout", 1, 60, st.timeoutMs / 1000, tr(" s"));
  form->addRow(tr("Timeout:"), m_timeout);
  m_rate = spin("spinUltimateRate", 1, 200, st.writesPerSecond, tr(" writes/s"));
  m_rate->setToolTip(tr("Memory writes (live editing, the Memory dock, typing) are spaced to at most this many a second"));
  form->addRow(tr("Rate limit:"), m_rate);
  m_poll = spin("spinUltimatePoll", 100, 10000, st.pollMs, tr(" ms"));
  m_poll->setSingleStep(100);
  m_poll->setToolTip(tr("How often Watches and Memory read the Ultimate when their auto refresh is on"));
  form->addRow(tr("Watch refresh:"), m_poll);
  m_watchLog = new QLineEdit(st.watchLog, this);
  m_watchLog->setObjectName("editUltimateWatchLog");
  m_watchLog->setPlaceholderText(tr("optional: a .csv file the watch values are added to"));
  auto* browse = new QPushButton(tr("Choose…"), this);
  connect(browse, &QPushButton::clicked, this, [this] {
    const QString f = QFileDialog::getSaveFileName(this, tr("Watch log"), m_watchLog->text(), tr("CSV (*.csv)"));
    if (!f.isEmpty()) m_watchLog->setText(f);
  });
  auto* logRow = new QHBoxLayout;
  logRow->addWidget(m_watchLog, 1);
  logRow->addWidget(browse);
  form->addRow(tr("Watch log:"), logRow);
  auto* safety = new QLabel(tr("C64Wizard only runs programs, mounts disks (unlinked: nothing is written back) and reads "
                               "and writes the C64's memory. It never changes the Ultimate's settings or files, and asks "
                               "before its first memory write in a session."),
                            this);
  safety->setWordWrap(true);
  form->addRow(QString(), safety);
  connect(test, &QPushButton::clicked, this, &UltimatePage::testConnection);
  connect(find, &QPushButton::clicked, this, &UltimatePage::findDevice);
}

void UltimatePage::testConnection() {
  const QString host = ultimate::normalizeHost(m_host->text());
  if (host.isEmpty()) {
    m_result->setText(tr("Enter the Ultimate's IP address first."));
    return;
  }
  m_client->cancelPending();
  m_client->setHost(host);
  m_client->setPassword(m_password->text());
  m_client->setTimeoutMs(m_timeout->value() * 1000);
  m_result->setText(tr("Connecting to %1…").arg(host));
  m_client->identify([this, host](const ultimate::Reply& r, const ultimate::DeviceInfo& info) {
    if (!r.ok) {
      m_result->setText(tr("✘ %1").arg(r.error));
      return;
    }
    m_deviceName = info.displayName();
    m_result->setText(tr("✔ %1 at %2").arg(m_deviceName, host));
  });
}

void UltimatePage::findDevice() {
  m_result->setText(tr("Looking for an Ultimate…"));
  tryCandidate(0);
}

void UltimatePage::tryCandidate(int index) {
  if (index >= candidates.size()) {
    m_result->setText(tr("No Ultimate answered at %1. Enter its IP address (the Ultimate shows it in its network "
                         "settings).")
                          .arg(candidates.join(", ")));
    return;
  }
  m_client->cancelPending();
  m_client->setHost(candidates[index]);
  m_client->setPassword(m_password->text());
  m_client->setTimeoutMs(1500);
  m_client->version([this, index](const ultimate::Reply& r) {
    // a 403 is an Ultimate too (with a password)
    if (r.ok || r.kind == ultimate::ErrorKind::Forbidden) {
      m_host->setText(m_client->host());
      testConnection();
      return;
    }
    tryCandidate(index + 1);
  });
}

void UltimatePage::save() const {
  auto st = ultimate::Settings::load();
  const QString host = ultimate::normalizeHost(m_host->text());
  if (host != st.host) st.deviceName.clear();
  if (!m_deviceName.isEmpty()) st.deviceName = m_deviceName;
  st.host = host;
  st.diskAction = ultimate::DiskAction(m_diskAction->currentData().toInt());
  st.drive = m_drive->currentData().toString() == "b" ? QChar('b') : QChar('a');
  st.timeoutMs = m_timeout->value() * 1000;
  st.writesPerSecond = m_rate->value();
  st.pollMs = m_poll->value();
  st.watchLog = m_watchLog->text().trimmed();
  st.save();
  if (!host.isEmpty() && m_password->text() != ultimate::password(host)) ultimate::setPassword(host, m_password->text());
}
