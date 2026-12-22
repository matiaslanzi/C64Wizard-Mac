#pragma once
// The Preferences dialog: its General and Machines pages, and the Appearance (ThemesPage), Keybindings
// (KeybindingsPage) and Ultimate (UltimatePage) pages.

#include <QDialog>
#include <QMap>
#include <QString>

#include <functional>

class QCheckBox;
class QComboBox;
class QFormLayout;
class QLineEdit;
class QSpinBox;
class QTabWidget;
class ThemesPage;
class KeybindingsPage;
struct ToolPaths;
namespace samplelibrary {
class OptionsWidget;
}

class PreferencesDialog : public QDialog {
  Q_OBJECT
public:
  explicit PreferencesDialog(QWidget* parent = nullptr);
  void accept() override;
  void reject() override;   // puts back the appearance, scheme and font shown while it was open
  ThemesPage* themesPage() const { return m_themes; }
  void showAppearance();
  void showUltimate();
  void showKeybindings();
  KeybindingsPage* keybindingsPage() const { return m_keybindings; }
  class UltimatePage* ultimatePage() const { return m_ultimate; }
  // Asks before Reset Templates puts the default templates back over the user's edits (tests
  // replace it).
  std::function<bool()> confirmResetTemplates;

private:
  QWidget* createGeneralPage(const ToolPaths& tools);
  void addToolRows(QFormLayout* form, const ToolPaths& tools);
  void addDebuggerRows(QFormLayout* form);
  void addFormatRows(QFormLayout* form);
  void addTemplatesRow(QFormLayout* form);
  QCheckBox* addCheckBox(QFormLayout* form, const char* name, const QString& text, bool checked);
  QLineEdit* addFileRow(QFormLayout* form, const QString& label, const QString& value, const QString& filter);
  QWidget* createMachinesPage(const ToolPaths& tools);
  void runSetupWizard();

  QLineEdit* m_java = nullptr;
  QLineEdit* m_kickAss = nullptr;
  QLineEdit* m_vice = nullptr;
  QLineEdit* m_c64Debugger = nullptr;
  QLineEdit* m_characterRom = nullptr;
  QMap<QString, QLineEdit*> m_emulatorEdits;
  QComboBox* m_debugWith = nullptr;
  QComboBox* m_runWith = nullptr;
  QCheckBox* m_c64DebuggerRemote = nullptr;
  QCheckBox* m_splash = nullptr;
  QCheckBox* m_minimap = nullptr;
  QCheckBox* m_basicUppercase = nullptr;
  // where samples and lessons open (SampleLibrary.hpp)
  samplelibrary::OptionsWidget* m_library = nullptr;
  // assembler formatting (Edit > Re-indent)
  QCheckBox* m_fmtTabs = nullptr;
  QSpinBox* m_fmtCode = nullptr;
  QSpinBox* m_fmtBlock = nullptr;
  QSpinBox* m_fmtComment = nullptr;
  QComboBox* m_fmtCase = nullptr;
  QCheckBox* m_fmtOnSave = nullptr;
  QTabWidget* m_tabs = nullptr;
  ThemesPage* m_themes = nullptr;
  KeybindingsPage* m_keybindings = nullptr;
  class UltimatePage* m_ultimate = nullptr;
};
