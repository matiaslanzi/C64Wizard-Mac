// The first-run Setup Wizard (see SetupWizard.hpp).

#include "SetupWizard.hpp"

#include "Branding.hpp"
#include "ToolPaths.hpp"
#include "UiStyle.hpp"
#include "UltimatePage.hpp"

#include <QAbstractButton>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QTemporaryDir>
#include <QVBoxLayout>

namespace setup {

namespace {
QString okText(const QString& s) { return uistyle::checkMark(true) + " " + s.toHtmlEscaped(); }
QString badText(const QString& s) { return uistyle::checkMark(false) + " " + s.toHtmlEscaped(); }

struct Run {
  bool started = false, finished = false;
  int exitCode = -1;
  QString output;
};

Run run(const QString& program, const QStringList& args, const QString& dir = {}, int timeoutMs = 20000) {
  Run r;
  QProcess p;
  if (!dir.isEmpty()) p.setWorkingDirectory(dir);
  p.setProcessChannelMode(QProcess::MergedChannels);
  p.start(program, args);
  r.started = p.waitForStarted(5000);
  if (!r.started) return r;
  r.finished = p.waitForFinished(timeoutMs);
  if (!r.finished) {
    p.kill();
    p.waitForFinished(1000);
  }
  r.exitCode = p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
  r.output = QString::fromLocal8Bit(p.readAll());
  return r;
}
}  // namespace

int javaMajorVersion(const QString& out) {
  const auto m = QRegularExpression(R"(version "(\d+)(?:\.(\d+))?)").match(out);
  if (!m.hasMatch()) return 0;
  const int first = m.captured(1).toInt();
  return first == 1 ? m.captured(2).toInt() : first;
}

Check checkJava(const QString& java) {
  if (java.trimmed().isEmpty()) return {false, QObject::tr("No Java was found.")};
  const Run r = run(java, {"-version"}, {}, 10000);
  if (!r.started) return {false, QObject::tr("%1 could not be started.").arg(java)};
  if (!r.finished) return {false, QObject::tr("%1 did not answer.").arg(java)};
  const QString first = r.output.trimmed().section('\n', 0, 0).trimmed();
  if (r.exitCode != 0)
    return {false, QObject::tr("%1 does not run (no Java installed?)%2").arg(java, first.isEmpty() ? "" : ": " + first)};
  const int major = javaMajorVersion(r.output);
  if (major > 0 && major < 8)
    return {false, QObject::tr("%1 is Java %2; Kick Assembler needs Java 8 or newer.").arg(java).arg(major)};
  return {true, QObject::tr("%1 (%2)").arg(first.isEmpty() ? QObject::tr("Java") : first, java)};
}

Check checkKickAss(const QString& jar, const QString& java) {
  if (jar.trimmed().isEmpty()) return {false, QObject::tr("KickAss.jar was not found.")};
  const QFileInfo fi(jar);
  if (!fi.isFile()) return {false, QObject::tr("%1 does not exist.").arg(jar)};
  if (fi.suffix().compare("jar", Qt::CaseInsensitive) != 0)
    return {false, QObject::tr("%1 is not a .jar file; choose KickAss.jar from the Kick Assembler folder.").arg(fi.fileName())};
  if (!checkJava(java).ok)
    return {false, QObject::tr("%1 is there, but it cannot be tried without a working Java (previous page).").arg(fi.fileName())};
  QTemporaryDir tmp;
  if (!tmp.isValid()) return {false, QObject::tr("Could not make a temporary folder to try Kick Assembler.")};
  QFile src(tmp.filePath("setupcheck.asm"));
  if (!src.open(QIODevice::WriteOnly)) return {false, QObject::tr("Could not write a test program.")};
  src.write("* = $1000\n        rts\n");
  src.close();
  const Run r = run(java, {"-jar", fi.absoluteFilePath(), "setupcheck.asm"}, tmp.path(), 30000);
  if (!r.started || !r.finished || r.exitCode != 0 || !QFileInfo::exists(tmp.filePath("setupcheck.prg"))) {
    QString why = r.output.trimmed().section('\n', -1).trimmed();
    return {false, QObject::tr("%1 did not assemble a test program%2").arg(fi.fileName(), why.isEmpty() ? "." : ": " + why)};
  }
  const auto m = QRegularExpression(R"(Kick Assembler (v[\d.]+))").match(r.output);
  return {true, QObject::tr("Kick Assembler %1 works (%2)").arg(m.hasMatch() ? m.captured(1) : QString(), fi.absoluteFilePath())};
}

QString resolveVice(const QString& path) {
  if (path.trimmed().isEmpty()) return {};
  const QFileInfo fi(path);
  if (fi.isFile()) return fi.isExecutable() ? fi.absoluteFilePath() : QString();
  if (!fi.isDir()) return {};
  const QDir d(fi.absoluteFilePath());
  // a VICE folder (bin/x64sc), VICE.app (Contents/Resources/bin), or x64sc.app inside a VICE folder
  const QStringList candidates{d.filePath("bin/x64sc"), d.filePath("Contents/Resources/bin/x64sc"), d.filePath("../bin/x64sc"),
                               d.filePath("Contents/MacOS/x64sc")};
  for (const QString& c : candidates)
    if (QFileInfo(c).isFile() && QFileInfo(c).isExecutable()) return QDir::cleanPath(QFileInfo(c).absoluteFilePath());
  return {};
}

Check checkVice(const QString& path) {
  if (path.trimmed().isEmpty()) return {false, QObject::tr("VICE was not found.")};
  const QString exe = resolveVice(path);
  if (exe.isEmpty()) return {false, QObject::tr("No x64sc program at %1.").arg(path)};
  // (x64sc --version does not work with the macOS wrapper scripts, so the files are checked)
  const QDir bin = QFileInfo(exe).absoluteDir();
  QStringList missing;
  for (const char* tool : {"petcat", "c1541"})
    if (!QFileInfo(bin.filePath(tool)).isFile()) missing << tool;
  if (!missing.isEmpty())
    return {false, QObject::tr("x64sc is at %1, but %2 is missing next to it; use the complete VICE folder.")
                       .arg(exe, missing.join(QObject::tr(" and ")))};
  return {true, QObject::tr("VICE: x64sc, petcat and c1541 in %1").arg(bin.path())};
}

Check checkC64Debugger(const QString& path) {
  if (path.trimmed().isEmpty())
    return {false, QObject::tr("C64 65XE NES Debugger was not found. It's optional: VICE debugging still works.")};
  const QString exe = c64debugger::executable(path);
  if (exe.isEmpty()) return {false, QObject::tr("No C64 65XE NES Debugger program in %1.").arg(path)};
  const QString v = c64debugger::version(path);
  return {true, v.isEmpty() ? QObject::tr("C64 65XE NES Debugger: %1").arg(path)
                            : QObject::tr("C64 65XE NES Debugger %1: %2").arg(v, path)};
}

Check checkViceEmulator(const ToolPaths& tools, const QString& name) {
  const QString machine = ToolPaths::viceEmulatorMachine(name);
  const QString path = tools.emulatorProgram(name);
  if (path.trimmed().isEmpty())
    return {false,
            QObject::tr("%1 was not found. It comes with VICE, next to x64sc; only %2 projects need it.").arg(name, machine)};
  const QFileInfo fi(path);
  if (!fi.isFile() || !fi.isExecutable()) return {false, QObject::tr("%1 is not a program.").arg(path)};
  return {true, QObject::tr("%1: %2").arg(machine, fi.absoluteFilePath())};
}

bool done() { return QSettings().value("setup/done", false).toBool(); }
void markDone() { QSettings().setValue("setup/done", true); }

bool needed() {
  if (done()) return false;
  const ToolPaths t = ToolPaths::load();
  return !checkJava(t.java).ok || !checkKickAss(t.kickAssJar, t.java).ok || !checkVice(t.vice).ok;
}

ToolPage::ToolPage(const QString& title, const QString& intro, const QString& url, const QString& value,
                   const QString& browseFilter, const QString& missingWarning, std::function<Check(const QString&)> check,
                   QWidget* parent)
    : QWizardPage(parent), m_missing(missingWarning), m_check(std::move(check)) {
  setTitle(title);
  auto* layout = new QVBoxLayout(this);
  auto* text = new QLabel(intro);
  text->setObjectName("intro");
  text->setWordWrap(true);
  text->setTextFormat(Qt::RichText);
  text->setTextInteractionFlags(Qt::TextBrowserInteraction);
  connect(text, &QLabel::linkActivated, this, [](const QString& l) { branding::openUrl(QUrl(l)); });
  layout->addWidget(text);
  layout->addSpacing(6);

  auto* row = new QHBoxLayout;
  m_edit = new QLineEdit(value);
  m_edit->setObjectName("path");
  m_edit->setMinimumWidth(360);
  auto* browse = new QPushButton(tr("Browse…"));
  browse->setObjectName("browse");
  row->addWidget(m_edit, 1);
  row->addWidget(browse);
  layout->addLayout(row);

  auto* buttons = new QHBoxLayout;
  auto* download = new QPushButton(tr("Open Download Page"));
  download->setObjectName("download");
  auto* again = new QPushButton(tr("Re-check"));
  again->setObjectName("recheck");
  buttons->addWidget(download);
  buttons->addWidget(again);
  buttons->addStretch(1);
  layout->addLayout(buttons);

  m_status = new QLabel;
  m_status->setObjectName("status");
  m_status->setWordWrap(true);
  m_status->setTextFormat(Qt::RichText);
  m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
  m_status->setMinimumHeight(60);
  m_status->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  layout->addWidget(m_status);
  layout->addStretch(1);

  connect(download, &QPushButton::clicked, this, [url] { branding::openUrl(QUrl(url)); });
  connect(browse, &QPushButton::clicked, this, [this, title, browseFilter] {
    const QString cur = m_edit->text();
    const QString start = cur.isEmpty() ? QStringLiteral("/Applications") : QFileInfo(cur).path();
    // a file, or (VICE) an .app bundle, which the panel treats as a file
    const QString f = QFileDialog::getOpenFileName(this, tr("Choose %1").arg(title), start, browseFilter);
    if (!f.isEmpty()) {
      m_edit->setText(f);
      recheck();
    }
  });
  connect(again, &QPushButton::clicked, this, &ToolPage::recheck);
  connect(m_edit, &QLineEdit::editingFinished, this, &ToolPage::recheck);
}

QString ToolPage::value() const { return m_edit->text().trimmed(); }
void ToolPage::setValue(const QString& v) {
  m_edit->setText(v);
  recheck();
}

void ToolPage::recheck() {
  m_last = m_check(value());
  m_status->setText(m_last.ok ? okText(m_last.message)
                              : badText(m_last.message) + "<br><br><i>" + m_missing.toHtmlEscaped() + "</i>");
}

SetupWizard::SetupWizard(QWidget* parent) : QWizard(parent) {
  setObjectName("SetupWizard");
  setWindowTitle(tr("%1 Setup").arg(branding::appName()));
  setWizardStyle(QWizard::MacStyle);
  setOption(QWizard::NoBackButtonOnStartPage);
  // the macOS style has no Cancel button: Skip Setup is a button of its own
  setButtonText(QWizard::CustomButton1, tr("Skip Setup"));
  setOption(QWizard::HaveCustomButton1);
  setButtonLayout({QWizard::CustomButton1, QWizard::Stretch, QWizard::BackButton, QWizard::NextButton, QWizard::FinishButton});
  connect(this, &QWizard::customButtonClicked, this, [this](int which) {
    if (which == QWizard::CustomButton1) reject();
  });
  button(QWizard::CustomButton1)->setObjectName("buttonSkipSetup");
  setMinimumSize(720, 520);
  resize(720, 540);
  setPixmap(QWizard::BackgroundPixmap, branding::wizardFigure(150, devicePixelRatioF() > 0 ? devicePixelRatioF() : 2.0));

  addPage(createWelcomePage());
  addToolPages(ToolPaths::load());
  addPage(createViceMachinesPage());
  addPage(createUltimatePage());
  auto* summary = createSummaryPage();
  addPage(summary);
  connect(this, &QWizard::currentIdChanged, this, [this, summary](int) {
    if (currentPage() == summary) updateSummary();
    if (currentPage() == m_viceMachines) updateViceMachines();
  });
  updateViceMachines();
}

QWizardPage* SetupWizard::createWelcomePage() {
  auto* intro = new QWizardPage;
  intro->setObjectName("pageWelcome");
  intro->setTitle(tr("Welcome to %1").arg(branding::appName()));
  auto* il = new QVBoxLayout(intro);
  auto* it =
      new QLabel(tr("<p>%1 builds C64 programs with <b>Kick Assembler</b>, a Java program, so it needs <b>Java</b>; it runs and "
                    "debugs them in <b>VICE</b>, the C64 emulator. None of them comes with %1.</p>"
                    "<p>The next pages look for each one, check that it works, and say where to get what is missing. Nothing "
                    "is downloaded or installed for you.</p>"
                    "<p>You can skip any page, change the paths later in Preferences, and run this again from "
                    "<b>Help &gt; Setup Wizard…</b></p>")
                     .arg(branding::appName()));
  it->setWordWrap(true);
  il->addWidget(it);
  il->addStretch(1);
  return intro;
}

// Java, Kick Assembler, VICE and the C64 65XE NES Debugger.
void SetupWizard::addToolPages(const ToolPaths& t) {
  m_java = new ToolPage(tr("Java"),
                        tr("<p>Kick Assembler needs <b>Java 8 or newer</b>. If none is found, install Eclipse Temurin from "
                           "<a href=\"%1\">adoptium.net</a> (the macOS .pkg), or with Homebrew:</p>"
                           "<p style=\"margin-left:12px\"><tt>brew&nbsp;install&nbsp;--cask&nbsp;temurin</tt><br>"
                           "or <tt>brew&nbsp;install&nbsp;openjdk</tt> and choose <tt>/opt/homebrew/opt/openjdk/bin/java</tt></p>"
                           "<p>Then click Re-check.</p>")
                            .arg(kJavaUrl),
                        kJavaUrl, t.java, {}, tr("You can skip this; building won't work until Java is set."), checkJava);
  m_java->setObjectName("pageJava");
  addPage(m_java);

  m_kick = new ToolPage(tr("Kick Assembler"),
                        tr("<p>Kick Assembler turns your source into a C64 program. Download the .zip from "
                           "<a href=\"%1\">theweb.dk/KickAssembler</a>, unzip it (for example into your home folder) and choose "
                           "<b>KickAss.jar</b> from it with Browse…. It is tried on a tiny test program.</p>")
                            .arg(kKickAssUrl),
                        kKickAssUrl, t.kickAssJar, tr("Kick Assembler (KickAss.jar);;Java archive (*.jar)"),
                        tr("You can skip this; building won't work until KickAss.jar is set."),
                        [this](const QString& jar) { return checkKickAss(jar, m_java->value()); });
  m_kick->setObjectName("pageKickAss");
  addPage(m_kick);

  m_vice = new ToolPage(
      tr("VICE"),
      tr("<p>VICE runs and debugs your programs. Download the macOS build (GTK3) from "
         "<a href=\"%1\">vice-emu.sourceforge.io</a> and drag its folder to Applications, or install it with "
         "Homebrew: <tt>brew&nbsp;install&nbsp;vice</tt>. Then choose <b>x64sc</b> in its <tt>bin</tt> folder (or the "
         "VICE folder or VICE.app).</p>")
          .arg(kViceUrl),
      kViceUrl, t.vice, {}, tr("You can skip this; Run and Debug won't work until VICE is set."), checkVice);
  m_vice->setObjectName("pageVice");
  addPage(m_vice);

  QString c64d = t.c64Debugger.isEmpty() ? ToolPaths::detectC64Debugger() : t.c64Debugger;
  m_c64Debugger =
      new ToolPage(tr("C64 65XE NES Debugger (optional)"),
                   tr("<p><b>C64 65XE NES Debugger</b> (now Retro Debugger) by Marcin Skoczylas (Slajerek) is an emulator with "
                      "its own debugger windows: memory maps, VIC and SID state, raster lines and more. %1 can start your "
                      "program in it with your source, labels and breakpoints. It is optional; the debugger built into %1 "
                      "uses VICE.</p>"
                      "<p>Download the macOS .zip from <a href=\"%2\">its GitHub releases</a>, unzip it, move the app to "
                      "Applications, and click Re-check (or choose the app with Browse…).</p>")
                       .arg(branding::appName(), c64debugger::kDownloadUrl),
                   c64debugger::kDownloadUrl, c64d, tr("Applications (*.app);;All files (*)"),
                   tr("You can skip this; VICE debugging still works."), checkC64Debugger);
  m_c64Debugger->setObjectName("pageC64Debugger");
  addPage(m_c64Debugger);
}

// VICE's other emulators come with it: this page only shows which are there.
QWizardPage* SetupWizard::createViceMachinesPage() {
  m_viceMachines = new QWizardPage;
  m_viceMachines->setObjectName("pageViceMachines");
  m_viceMachines->setTitle(tr("Other machines: VICE's emulators (optional)"));
  auto* vl = new QVBoxLayout(m_viceMachines);
  auto* vintro = new QLabel(
      tr("<p>Projects for the VIC-20, C128, Plus/4 and C16, PET, CBM-II, C64 DTV and C64 with SuperCPU run and debug in "
         "VICE's emulator for that machine. They come with VICE, in the same <tt>bin</tt> folder as x64sc, so there "
         "is nothing more to install. To use another copy of one, set it in Preferences &gt; Machines.</p>"));
  vintro->setObjectName("intro");
  vintro->setWordWrap(true);
  vl->addWidget(vintro);
  m_viceMachinesList = new QLabel;
  m_viceMachinesList->setObjectName("status");
  m_viceMachinesList->setTextFormat(Qt::RichText);
  m_viceMachinesList->setWordWrap(true);
  vl->addWidget(m_viceMachinesList);
  auto* recheck = new QPushButton(tr("Re-check"));
  recheck->setObjectName("recheck");
  connect(recheck, &QPushButton::clicked, this, &SetupWizard::updateViceMachines);
  auto* rl = new QHBoxLayout;
  rl->addWidget(recheck);
  rl->addStretch(1);
  vl->addLayout(rl);
  vl->addStretch(1);
  return m_viceMachines;
}

QWizardPage* SetupWizard::createUltimatePage() {
  m_ultimatePage = new QWizardPage;
  m_ultimatePage->setObjectName("pageUltimate");
  m_ultimatePage->setTitle(tr("A real C64: the Ultimate (optional)"));
  m_ultimatePage->setSubTitle(
      tr("Skip this page if you don't have an Ultimate 64, C64 Ultimate or 1541 Ultimate-II+. "
         "You can set it up later in Preferences > Ultimate."));
  auto* ul = new QVBoxLayout(m_ultimatePage);
  m_ultimate = new UltimatePage(m_ultimatePage);
  m_ultimate->setObjectName("ultimatePage");
  ul->addWidget(m_ultimate);
  return m_ultimatePage;
}

QWizardPage* SetupWizard::createSummaryPage() {
  auto* summary = new QWizardPage;
  summary->setObjectName("pageSummary");
  summary->setTitle(tr("Summary"));
  summary->setFinalPage(true);
  auto* sl = new QVBoxLayout(summary);
  m_summary = new QLabel;
  m_summary->setObjectName("summary");
  m_summary->setWordWrap(true);
  m_summary->setTextFormat(Qt::RichText);
  sl->addWidget(m_summary);
  sl->addStretch(1);
  return summary;
}

void SetupWizard::updateViceMachines() {
  ToolPaths t = ToolPaths::load();
  const QString vice = resolveVice(m_vice->value());
  t.vice = vice.isEmpty() ? m_vice->value() : vice;
  QString html;
  for (const QString& e : ToolPaths::viceEmulators()) {
    const Check c = checkViceEmulator(t, e);
    html += QString("<p>%1 <b>%2</b> (%3)<br>%4</p>")
                .arg(uistyle::checkMark(c.ok), ToolPaths::viceEmulatorMachine(e), e, c.message.toHtmlEscaped());
  }
  m_viceMachinesList->setText(html);
}

QString SetupWizard::viceMachinesText() const { return m_viceMachinesList->text(); }

void SetupWizard::updateSummary() {
  m_java->recheck();
  m_kick->recheck();
  m_vice->recheck();
  m_c64Debugger->recheck();
  auto line = [](const QString& name, const Check& c) {
    return QString("<p>%1 <b>%2</b><br>%3</p>").arg(uistyle::checkMark(c.ok), name, c.message.toHtmlEscaped());
  };
  QString html = line(tr("Java"), m_java->lastCheck()) + line(tr("Kick Assembler"), m_kick->lastCheck()) +
                 line(tr("VICE"), m_vice->lastCheck());
  if (m_c64Debugger->lastCheck().ok) html += line(tr("C64 65XE NES Debugger"), m_c64Debugger->lastCheck());
  else html += tr("<p>– <b>C64 65XE NES Debugger</b> (optional)<br>not set; VICE debugging still works</p>");
  auto optional = [&](const QString& name, const Check& c, const QString& missing) {
    html += c.ok ? line(name, c) : QString("<p>– <b>%1</b> (optional)<br>%2</p>").arg(name, missing.toHtmlEscaped());
  };
  {
    ToolPaths t = ToolPaths::load();
    const QString vice = resolveVice(m_vice->value());
    t.vice = vice.isEmpty() ? m_vice->value() : vice;
    QStringList found, missing;
    for (const QString& e : ToolPaths::viceEmulators())
      (checkViceEmulator(t, e).ok ? found : missing) << ToolPaths::viceEmulatorMachine(e);
    if (missing.isEmpty()) optional(tr("Other machines (VICE)"), {true, found.join(", ")}, {});
    else
      optional(tr("Other machines (VICE)"), {false, {}},
               found.isEmpty() ? tr("none found; only their projects need them")
                               : tr("found: %1; missing: %2").arg(found.join(", "), missing.join(", ")));
  }
  const bool all = m_java->lastCheck().ok && m_kick->lastCheck().ok && m_vice->lastCheck().ok;
  // ("Done" on macOS, "Finish" elsewhere)
  const QString finish = buttonText(QWizard::FinishButton).remove('&').remove(QChar(0x2026)).remove(" >");
  html += all ? tr("<p>Everything is ready. Click %1, then try <b>Help &gt; Open Sample Project</b>.</p>").arg(finish)
              : tr("<p>%1 saves what you have; set the rest later in Preferences. Building needs Java and "
                   "Kick Assembler, Run and Debug need VICE.</p>")
                    .arg(finish);
  m_summary->setText(html);
}

QString SetupWizard::summaryText() const { return m_summary->text(); }

void SetupWizard::accept() {
  ToolPaths t = ToolPaths::load();
  t.java = m_java->value();
  t.kickAssJar = m_kick->value();
  const QString vice = resolveVice(m_vice->value());
  t.vice = vice.isEmpty() ? m_vice->value() : vice;
  t.c64Debugger = m_c64Debugger->lastCheck().ok ? m_c64Debugger->value() : QString();
  t.save();
  m_ultimate->save();
  markDone();
  QWizard::accept();
}

void SetupWizard::reject() {
  markDone();
  QWizard::reject();
}

}  // namespace setup
