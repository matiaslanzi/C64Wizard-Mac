// The Ultimate dock (see UltimatePanel.hpp).

#include "UltimatePanel.hpp"

#include "UltimateClient.hpp"
#include "UltimateSettings.hpp"

#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

UltimatePanel::UltimatePanel(ultimate::Client* client, QWidget* parent) : QWidget(parent), m_client(client) {
  setObjectName("UltimatePanel");
  auto* l = new QVBoxLayout(this);
  l->setContentsMargins(4, 4, 4, 4);
  m_status = new QLabel(this);
  m_status->setObjectName("ultimateStatus");
  m_status->setWordWrap(true);
  m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
  l->addWidget(m_status);

  auto button = [this](const QString& text, const char* name, const QString& tip) {
    auto* b = new QPushButton(text, this);
    b->setObjectName(name);
    b->setToolTip(tip);
    b->setAutoDefault(false);
    return b;
  };
  auto* grid = new QGridLayout;
  auto* test = button(tr("Test Connection"), "buttonUltimateTest", tr("Ask the Ultimate for its name and firmware"));
  auto* run = button(tr("Run File…"), "buttonUltimateRunFile",
                     tr("Run a PRG, mount and run a disk image (D64, G64, D71, G71, D81), start a cartridge (CRT) "
                        "or play a SID tune on the Ultimate"));
  auto* reset = button(tr("Reset"), "buttonUltimateReset", tr("Reset the C64 (the Ultimate's settings stay as they are)"));
  auto* reboot = button(tr("Reboot"), "buttonUltimateReboot",
                        tr("Reset the C64 and set up the cartridge again (as the Ultimate's own Reboot does)"));
  auto* pause = button(tr("Pause"), "buttonUltimatePause", tr("Stop the C64's CPU (its timers keep running)"));
  auto* resume = button(tr("Resume"), "buttonUltimateResume", tr("Let the C64's CPU run again"));
  grid->addWidget(test, 0, 0);
  grid->addWidget(run, 0, 1);
  grid->addWidget(reset, 1, 0);
  grid->addWidget(reboot, 1, 1);
  grid->addWidget(pause, 2, 0);
  grid->addWidget(resume, 2, 1);
  l->addLayout(grid);

  auto* typeRow = new QHBoxLayout;
  m_type = new QLineEdit(this);
  m_type->setObjectName("editUltimateType");
  m_type->setPlaceholderText(tr("Type on the C64, e.g. LIST"));
  m_type->setToolTip(
      tr("Puts the text in the C64's keyboard buffer (10 keys at a time). Return is sent after it; "
         "write \\n for more Returns."));
  auto* type = button(tr("Type"), "buttonUltimateType", m_type->toolTip());
  typeRow->addWidget(m_type, 1);
  typeRow->addWidget(type);
  l->addLayout(typeRow);
  l->addStretch(1);

  auto report = [this](const QString& what) {
    return [this, what](const ultimate::Reply& r) {
      if (log) log(r.ok ? tr("Ultimate: %1 (%2 ms)").arg(what).arg(r.elapsedMs) : tr("Ultimate: %1").arg(r.error));
    };
  };
  connect(test, &QPushButton::clicked, this, &UltimatePanel::refreshConnection);
  connect(run, &QPushButton::clicked, this, [this] {
    const QString path = chooseFile ? chooseFile()
                                    : QFileDialog::getOpenFileName(this, tr("Run on Ultimate"), QString(),
                                                                   tr("C64 files (*.prg *.d64 *.g64 *.d71 *.g71 *.d81 "
                                                                      "*.crt *.sid);;All files (*)"));
    if (!path.isEmpty() && runFile) runFile(path);
  });
  connect(reset, &QPushButton::clicked, this, [this, report] { m_client->reset(report(tr("reset"))); });
  connect(reboot, &QPushButton::clicked, this, [this, report] { m_client->reboot(report(tr("rebooted"))); });
  connect(pause, &QPushButton::clicked, this, [this, report] { m_client->pause(report(tr("paused"))); });
  connect(resume, &QPushButton::clicked, this, [this, report] { m_client->resume(report(tr("resumed"))); });
  auto typeNow = [this, report] {
    QString text = m_type->text();
    if (text.isEmpty()) return;
    if (allowWrites && !allowWrites()) return;
    text.replace("\\n", "\n");
    m_client->typeText(text + "\n", report(tr("typed %1").arg(m_type->text())));
    m_type->clear();
  };
  connect(type, &QPushButton::clicked, this, typeNow);
  connect(m_type, &QLineEdit::returnPressed, this, typeNow);
  connect(m_client, &ultimate::Client::replied, this, [this](bool ok, const QString& error) {
    if (!ok) setStatus(false, error);
    else if (m_status->property("ok").toBool() == false) setStatus(true, tr("Connected to %1").arg(m_client->host()));
  });
  const auto s = ultimate::Settings::load();
  setStatus(s.configured(), s.configured() ? tr("Ultimate: %1 (%2). Test Connection checks it.")
                                                 .arg(s.deviceName.isEmpty() ? tr("not tested yet") : s.deviceName, s.host)
                                           : tr("No Ultimate set up: enter its IP address in Preferences > Ultimate."));
  m_status->setProperty("ok", false);
}

void UltimatePanel::setStatus(bool ok, const QString& text) {
  m_status->setProperty("ok", ok);
  m_status->setText(QString("<span style=\"color:%1\">●</span> %2").arg(ok ? "#2e9d4b" : "#d23c3c", text.toHtmlEscaped()));
}

void UltimatePanel::refreshConnection() {
  const auto s = ultimate::Settings::load();
  if (!s.configured()) {
    setStatus(false, tr("No Ultimate set up: enter its IP address in Preferences > Ultimate."));
    return;
  }
  setStatus(false, tr("Connecting to %1…").arg(s.host));
  m_client->identify([this](const ultimate::Reply& r, const ultimate::DeviceInfo& info) {
    if (!r.ok) {
      setStatus(false, r.error);
      return;
    }
    auto st = ultimate::Settings::load();
    st.deviceName = info.displayName();
    st.save();
    setStatus(true, tr("Connected: %1 at %2").arg(info.displayName(), m_client->host()));
    if (log) log(tr("Ultimate: %1 at %2").arg(info.displayName(), m_client->host()));
  });
}
