// The Preferences dialog and its General and Machines pages (see Preferences.hpp).

#include "Preferences.hpp"

#include "AppSettings.hpp"
#include "Keybindings.hpp"
#include "SampleLibrary.hpp"
#include "SetupWizard.hpp"
#include "TemplateFolder.hpp"
#include "ThemesPage.hpp"
#include "ToolPaths.hpp"
#include "UltimatePage.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>

PreferencesDialog::PreferencesDialog(QWidget* parent) : QDialog(parent) {
  setWindowTitle(tr("Preferences"));
  confirmResetTemplates = [this] {
    return QMessageBox::question(this, tr("Reset Templates"),
                                 tr("Put C64Wizard's own templates back? Your changes to them are lost; files you added "
                                    "are kept.")) == QMessageBox::Yes;
  };
  const ToolPaths tools = ToolPaths::load();
  QWidget* general = createGeneralPage(tools);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  m_tabs = new QTabWidget(this);
  m_tabs->setObjectName("preferencesTabs");
  m_tabs->addTab(general, tr("General"));
  m_tabs->addTab(createMachinesPage(tools), tr("Machines"));
  m_themes = new ThemesPage(this);
  m_themes->setObjectName("themesPage");
  m_tabs->addTab(m_themes, tr("Appearance"));
  m_keybindings = new KeybindingsPage(this);
  m_keybindings->setObjectName("keybindingsPage");
  m_tabs->addTab(m_keybindings, tr("Keybindings"));
  m_ultimate = new UltimatePage(this);
  m_ultimate->setObjectName("ultimatePage");
  m_tabs->addTab(m_ultimate, tr("Ultimate"));
  auto* layout = new QVBoxLayout(this);
  layout->addWidget(m_tabs);
  layout->addWidget(buttons);
}

// ======================================================================= General

QWidget* PreferencesDialog::createGeneralPage(const ToolPaths& tools) {
  auto* form = new QFormLayout;
  addToolRows(form, tools);
  addDebuggerRows(form);
  m_splash = addCheckBox(form, "checkShowSplash", tr("Show splash screen at startup"), settings::showSplash());
  m_minimap = addCheckBox(form, "checkShowMinimap", tr("Show minimap in source editors"), settings::minimap());
  m_basicUppercase =
      addCheckBox(form, "checkBasicUppercase", tr("Show BASIC in uppercase, as the C64 does"), settings::basicUppercase());
  m_basicUppercase->setToolTip(
      tr("Letters typed without Shift show in uppercase and shifted letters as graphics, as on the C64. "
         "The file keeps petcat's text, so the program builds and runs the same."));
  addFormatRows(form);
  addTemplatesRow(form);
  // Samples and Tutorials: open them in place, or copy them to a folder (SampleLibrary.hpp)
  m_library = new samplelibrary::OptionsWidget(this);
  form->addRow(tr("Samples and Tutorials:"), m_library);
  auto* wizard = new QPushButton(tr("Run Setup Wizard…"), this);
  wizard->setObjectName("buttonSetupWizard");
  connect(wizard, &QPushButton::clicked, this, &PreferencesDialog::runSetupWizard);
  form->addRow(tr("Tools:"), wizard);
  auto* page = new QWidget(this);
  page->setLayout(form);
  return page;
}

QCheckBox* PreferencesDialog::addCheckBox(QFormLayout* form, const char* name, const QString& text, bool checked) {
  auto* box = new QCheckBox(text, this);
  box->setObjectName(name);
  box->setChecked(checked);
  form->addRow(QString(), box);
  return box;
}

QLineEdit* PreferencesDialog::addFileRow(QFormLayout* form, const QString& label, const QString& value, const QString& filter) {
  auto* edit = new QLineEdit(value, this);
  edit->setMinimumWidth(420);
  auto* browse = new QPushButton(tr("Choose…"), this);
  connect(browse, &QPushButton::clicked, this, [this, edit, filter] {
    const QString f = QFileDialog::getOpenFileName(this, tr("Choose file"), QFileInfo(edit->text()).path(), filter);
    if (!f.isEmpty()) edit->setText(f);
  });
  auto* row = new QHBoxLayout;
  row->addWidget(edit);
  row->addWidget(browse);
  form->addRow(label, row);
  return edit;
}

void PreferencesDialog::addToolRows(QFormLayout* form, const ToolPaths& t) {
  m_kickAss = addFileRow(form, tr("Kick Assembler (KickAss.jar):"), t.kickAssJar, tr("Java archive (*.jar)"));
  m_java = addFileRow(form, tr("Java:"), t.java, {});
  m_vice = addFileRow(form, tr("VICE (x64sc):"), t.vice, {});
  m_c64Debugger = addFileRow(form, tr("C64 65XE NES Debugger:"), t.c64Debugger, tr("Applications (*.app);;All files (*)"));
  m_c64Debugger->setObjectName("editC64Debugger");
  m_c64Debugger->setPlaceholderText(tr("optional: Retro Debugger.app"));
  m_characterRom =
      addFileRow(form, tr("C64 character ROM:"), t.characterRom, tr("ROM files (*.bin *.rom chargen*);;All files (*)"));
  m_characterRom->setObjectName("editCharacterRom");
  m_characterRom->setPlaceholderText(tr("optional: VICE's C64/chargen-901225-01.bin is used"));
  m_characterRom->setToolTip(
      tr("The 4 KB C64 character ROM for Load ROM Charset, new charsets and the C64 font. "
         "C64Wizard comes without ROMs: it reads VICE's, or the file set here."));
}

// Which emulator Run and Debug use, and how the C64 65XE NES Debugger is driven.
void PreferencesDialog::addDebuggerRows(QFormLayout* form) {
  auto* detect = new QPushButton(tr("Find"), this);
  detect->setObjectName("buttonDetectC64Debugger");
  detect->setToolTip(tr("Look in Applications, ~/Applications, Homebrew and Spotlight"));
  connect(detect, &QPushButton::clicked, this, [this] {
    const QString found = ToolPaths::detectC64Debugger();
    if (!found.isEmpty()) m_c64Debugger->setText(found);
    else m_c64Debugger->setPlaceholderText(tr("not found: get it from GitHub (Setup Wizard)"));
  });
  auto combo = [this](const char* name, ToolPaths::Emulator current) {
    auto* c = new QComboBox(this);
    c->setObjectName(name);
    c->addItem(tr("VICE (built-in debugger)"), int(ToolPaths::Emulator::Vice));
    c->addItem(tr("C64 65XE NES Debugger"), int(ToolPaths::Emulator::C64Debugger));
    c->setCurrentIndex(c->findData(int(current)));
    return c;
  };
  m_debugWith = combo("comboDebugWith", ToolPaths::debugWith());
  m_runWith = combo("comboRunWith", ToolPaths::runWith());
  m_runWith->setItemText(0, tr("VICE"));
  auto* h = new QHBoxLayout;
  h->addWidget(new QLabel(tr("Debug with"), this));
  h->addWidget(m_debugWith);
  h->addWidget(new QLabel(tr("Run with"), this));
  h->addWidget(m_runWith);
  h->addStretch();
  h->addWidget(detect);
  form->addRow(QString(), h);
  m_c64DebuggerRemote = new QCheckBox(tr("Control the C64 65XE NES Debugger from C64Wizard's panels (turns on its "
                                         "WebSockets server, port 3563)"),
                                      this);
  m_c64DebuggerRemote->setObjectName("checkC64DebuggerRemote");
  m_c64DebuggerRemote->setChecked(ToolPaths::c64DebuggerRemote());
  m_c64DebuggerRemote->setToolTip(
      tr("When you debug in it, Continue, Pause, the steps, registers, memory and "
         "breakpoints in C64Wizard drive it. Its settings file is changed once (a copy "
         "is kept as settings.hjson.before-c64wizard)."));
  form->addRow(QString(), m_c64DebuggerRemote);
}

// Edit > Re-indent for assembler sources
void PreferencesDialog::addFormatRows(QFormLayout* form) {
  const auto format = settings::asmFormat();
  auto spin = [this](const char* name, int lo, int hi, int value, const QString& special = {}) {
    auto* sp = new QSpinBox(this);
    sp->setObjectName(name);
    sp->setRange(lo, hi);
    sp->setValue(value);
    if (!special.isEmpty()) sp->setSpecialValueText(special);
    return sp;
  };
  m_fmtCode = spin("spinFormatCodeColumn", 1, 40, format.codeColumn);
  m_fmtBlock = spin("spinFormatBlockIndent", 1, 16, format.blockIndent);
  m_fmtComment = spin("spinFormatCommentColumn", 0, 120, format.commentColumn, tr("leave as is"));
  m_fmtTabs = new QCheckBox(tr("Fill with tabs (4 columns wide)"), this);
  m_fmtTabs->setObjectName("checkFormatTabs");
  m_fmtTabs->setChecked(format.useTabs);
  m_fmtCase = new QComboBox(this);
  m_fmtCase->setObjectName("comboFormatCase");
  m_fmtCase->addItems({tr("leave as written"), tr("lowercase")});
  m_fmtCase->setToolTip(tr("Kick Assembler only knows lowercase mnemonics (LDA is an error), so there is no uppercase"));
  m_fmtCase->setCurrentIndex(format.mnemonicCase == c64::kickass::MnemonicCase::Lower ? 1 : 0);
  m_fmtOnSave = new QCheckBox(tr("Re-indent assembler sources when saving"), this);
  m_fmtOnSave->setObjectName("checkFormatOnSave");
  m_fmtOnSave->setChecked(settings::asmFormatOnSave());
  auto* columns = new QHBoxLayout;
  columns->addWidget(new QLabel(tr("code at column"), this));
  columns->addWidget(m_fmtCode);
  columns->addWidget(new QLabel(tr("blocks +"), this));
  columns->addWidget(m_fmtBlock);
  columns->addWidget(new QLabel(tr("comments at"), this));
  columns->addWidget(m_fmtComment);
  columns->addStretch();
  form->addRow(tr("Re-indent:"), columns);
  form->addRow(QString(), m_fmtTabs);
  auto* caseRow = new QHBoxLayout;
  caseRow->addWidget(new QLabel(tr("Mnemonics:"), this));
  caseRow->addWidget(m_fmtCase);
  caseRow->addStretch();
  form->addRow(QString(), caseRow);
  form->addRow(QString(), m_fmtOnSave);
}

// The templates of New Project and New File, files the user edits (TemplateFolder.hpp).
void PreferencesDialog::addTemplatesRow(QFormLayout* form) {
  auto* show = new QPushButton(tr("Show Templates Folder"), this);
  show->setObjectName("buttonShowTemplates");
  show->setToolTip(
      tr("The files New Project and New File start from. Edit one and the next new project or file "
         "uses it; {{title}} is replaced with the name. See README.txt there."));
  connect(show, &QPushButton::clicked, this, [this] {
    QString error;
    if (!templatefolder::reveal(&error)) QMessageBox::warning(this, tr("Templates"), error);
  });
  auto* reset = new QPushButton(tr("Reset Templates…"), this);
  reset->setObjectName("buttonResetTemplates");
  reset->setToolTip(tr("Puts C64Wizard's own templates back; files you added are kept."));
  connect(reset, &QPushButton::clicked, this, [this] {
    if (!confirmResetTemplates()) return;
    QString error;
    if (!templatefolder::prepare(true, &error)) QMessageBox::warning(this, tr("Templates"), error);
  });
  auto* row = new QHBoxLayout;
  row->addWidget(show);
  row->addWidget(reset);
  row->addStretch();
  form->addRow(tr("Templates:"), row);
}

void PreferencesDialog::runSetupWizard() {
  setup::SetupWizard wizard(this);
  if (wizard.exec() != QDialog::Accepted) return;
  // show what the wizard saved
  const ToolPaths t = ToolPaths::load();
  m_java->setText(t.java);
  m_kickAss->setText(t.kickAssJar);
  m_vice->setText(t.vice);
  m_c64Debugger->setText(t.c64Debugger);
  m_characterRom->setText(t.characterRom);
  for (auto it = m_emulatorEdits.begin(); it != m_emulatorEdits.end(); ++it) it.value()->setText(t.emulators.value(it.key()));
}

// ======================================================================= Machines

// VICE's emulators of the other machines (a project's machine picks one).
QWidget* PreferencesDialog::createMachinesPage(const ToolPaths& tools) {
  auto* form = new QFormLayout;
  for (const QString& emulator : ToolPaths::viceEmulators()) {
    ToolPaths withoutIt = tools;
    withoutIt.emulators.remove(emulator);
    const QString found = withoutIt.emulatorProgram(emulator);
    auto* edit = new QLineEdit(tools.emulators.value(emulator), this);
    edit->setObjectName("edit" + emulator.left(1).toUpper() + emulator.mid(1));   // editXvic, editX128 ...
    edit->setMinimumWidth(380);
    edit->setPlaceholderText(found.isEmpty() ? tr("not found next to x64sc") : tr("next to x64sc: %1").arg(found));
    auto* browse = new QPushButton(tr("Choose…"), this);
    connect(browse, &QPushButton::clicked, this, [this, edit] {
      const QString start = edit->text().isEmpty() ? QStringLiteral("/Applications") : QFileInfo(edit->text()).path();
      const QString f = QFileDialog::getOpenFileName(this, tr("Choose file"), start, tr("Programs and applications (*)"));
      if (!f.isEmpty()) edit->setText(f);
    });
    auto* row = new QHBoxLayout;
    row->addWidget(edit, 1);
    row->addWidget(browse);
    form->addRow(tr("%1 (VICE %2):").arg(ToolPaths::viceEmulatorMachine(emulator), emulator), row);
    m_emulatorEdits[emulator] = edit;
  }
  auto* note = new QLabel(tr("These come with VICE, next to x64sc, and are found there by themselves: set one only to "
                             "use another copy. A project's machine (Project > Project Settings…) chooses the emulator "
                             "for Run and Debug; C64 projects use x64sc (General tab)."),
                          this);
  note->setWordWrap(true);
  form->addRow(QString(), note);
  auto* page = new QWidget(this);
  page->setObjectName("machinesPage");
  page->setLayout(form);
  return page;
}

// ======================================================================= OK and Cancel

void PreferencesDialog::showAppearance() { m_tabs->setCurrentWidget(m_themes); }
void PreferencesDialog::showKeybindings() { m_tabs->setCurrentWidget(m_keybindings); }
void PreferencesDialog::showUltimate() { m_tabs->setCurrentWidget(m_ultimate); }

void PreferencesDialog::reject() {
  m_themes->revert();
  QDialog::reject();
}

void PreferencesDialog::accept() {
  ToolPaths t;
  t.java = m_java->text().trimmed();
  t.kickAssJar = m_kickAss->text().trimmed();
  t.vice = m_vice->text().trimmed();
  t.c64Debugger = m_c64Debugger->text().trimmed();
  t.characterRom = m_characterRom->text().trimmed();
  for (auto it = m_emulatorEdits.begin(); it != m_emulatorEdits.end(); ++it)
    if (const QString v = it.value()->text().trimmed(); !v.isEmpty()) t.emulators[it.key()] = v;
  t.save();
  ToolPaths::setDebugWith(ToolPaths::Emulator(m_debugWith->currentData().toInt()));
  ToolPaths::setRunWith(ToolPaths::Emulator(m_runWith->currentData().toInt()));
  ToolPaths::setC64DebuggerRemote(m_c64DebuggerRemote->isChecked());
  settings::setShowSplash(m_splash->isChecked());
  settings::setMinimap(m_minimap->isChecked());
  settings::setBasicUppercase(m_basicUppercase->isChecked());
  c64::kickass::FormatOptions format;
  format.codeColumn = m_fmtCode->value();
  format.blockIndent = m_fmtBlock->value();
  format.commentColumn = m_fmtComment->value();
  format.useTabs = m_fmtTabs->isChecked();
  format.mnemonicCase = m_fmtCase->currentIndex() == 1 ? c64::kickass::MnemonicCase::Lower : c64::kickass::MnemonicCase::Keep;
  settings::setAsmFormat(format);
  settings::setAsmFormatOnSave(m_fmtOnSave->isChecked());
  if (m_library->copy() != samplelibrary::copyEnabled() || QDir(m_library->chosenFolder()) != QDir(samplelibrary::folder()))
    samplelibrary::setAsked();   // chosen here already: the first sample or lesson needn't ask
  samplelibrary::save(m_library->copy(), m_library->chosenFolder());
  m_themes->commit();
  m_ultimate->save();
  m_keybindings->save();
  QDialog::accept();
}
