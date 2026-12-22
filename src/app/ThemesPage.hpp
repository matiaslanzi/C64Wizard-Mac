#pragma once
// Preferences > Appearance: the app appearance, the editor font and the color schemes (built in
// and custom), with live previews of Kick Assembler and BASIC source.

#include <functional>

#include <QHash>
#include <QWidget>

#include "ThemeManager.hpp"

class CodeEditor;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QLayout;
class QLabel;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTreeWidget;

// Preferences > Appearance: app appearance, editor font, color schemes (built in and custom
// JSON files), a color editor for custom schemes and a live preview. Changes show at once in
// every open editor; commit() keeps them (OK), revert() puts the old ones back (Cancel).
class ThemesPage : public QWidget {
  Q_OBJECT
public:
  explicit ThemesPage(QWidget* parent = nullptr);

  void commit();
  void revert();

  // the scheme selected in the list ("auto", "dark", "file:Mine")
  QString selectedKey() const;
  bool selectKey(const QString& key);
  // the scheme as it is being edited (unsaved color changes included)
  c64::theme::Scheme selectedScheme() const;
  // sets a role's style in the selected custom scheme; false for built-ins
  bool setRoleStyle(c64::theme::Role role, const c64::theme::Style& style);
  QString contrastText() const;
  CodeEditor* asmPreview() const { return m_asm; }

  // Dialog hooks (tests replace them)
  std::function<QString(const QString& title, const QString& label, const QString& value)> askName;
  std::function<QString()> askImportFile;
  std::function<QString(const QString& suggested)> askExportFile;
  std::function<QColor(const QColor& initial)> askColor;
  std::function<bool(const QString& question)> askYesNo;
  std::function<void(const QString& message)> showError;

private:
  void createDialogs();
  QPushButton* createButton(const char* name, const QString& text);
  QFormLayout* createAppearanceRows();
  QLayout* createSchemeColumn();
  QLayout* createColorColumn();
  QLayout* createPreviewColumn();
  void connectControls();
  void reload(const QString& select);
  void selectionChanged();
  void roleChanged();
  void showRoles();
  void editRole(const std::function<void(c64::theme::Style&)>& change);
  void previewSelected();
  void updateButtons();
  void duplicate();
  void rename();
  void remove();
  void importScheme();
  void exportScheme();
  c64::theme::Role currentRole() const;

  QComboBox* m_appearance = nullptr;
  QComboBox* m_font = nullptr;
  QSpinBox* m_fontSize = nullptr;
  QListWidget* m_list = nullptr;
  QPushButton* m_duplicate = nullptr;
  QPushButton* m_rename = nullptr;
  QPushButton* m_delete = nullptr;
  QPushButton* m_import = nullptr;
  QPushButton* m_export = nullptr;
  QTreeWidget* m_roles = nullptr;
  QPushButton* m_color = nullptr;
  QCheckBox* m_bold = nullptr;
  QCheckBox* m_italic = nullptr;
  QLabel* m_hint = nullptr;
  QLabel* m_contrast = nullptr;
  CodeEditor* m_asm = nullptr;
  CodeEditor* m_basic = nullptr;

  QList<ThemeManager::Entry> m_entries;
  QHash<QString, c64::theme::Scheme> m_edited;   // custom schemes with unsaved color changes
  // to put back on Cancel
  QString m_oldKey, m_oldFont;
  int m_oldSize = 13;
  ThemeManager::AppearanceMode m_oldAppearance = ThemeManager::AppearanceMode::System;
  bool m_loading = false;
};
