// Preferences > Appearance (see ThemesPage.hpp).

#include "ThemesPage.hpp"

#include "CodeEditor.hpp"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTreeWidget>
#include <QVBoxLayout>

using namespace c64::theme;

namespace {
constexpr int kKeyRole = Qt::UserRole;
constexpr int kRoleRole = Qt::UserRole + 1;

const char* kSampleAsm =
    "// Border colors, a raster bar and a counter\n"
    ".const BORDER = $d020\n"
    "BasicUpstart2(start)\n"
    "        * = $0810 \"Main\"\n"
    "start:  sei\n"
    "        lda #$06            // blue\n"
    "        sta BORDER\n"
    "loop:   inc counter\n"
    "        lax ($fb),y         // undocumented\n"
    "        jmp loop\n"
    "counter: .byte 0, %1010\n"
    "#import \"music.asm\"\n";
const char* kSampleBasic =
    "10 rem color bars\n"
    "20 poke 53280,6:print \"{clr}{wht}hello\"\n"
    "30 for i=1 to 10:gosub 100:next\n"
    "40 goto 20\n";

QIcon swatch(const QColor& c) {
  QPixmap pm(18, 12);
  pm.fill(c);
  QPainter p(&pm);
  p.setPen(QColor(128, 128, 128));
  p.drawRect(pm.rect().adjusted(0, 0, -1, -1));
  return QIcon(pm);
}
}  // namespace

ThemesPage::ThemesPage(QWidget* parent) : QWidget(parent) {
  ThemeManager& tm = ThemeManager::instance();
  m_oldKey = tm.schemeKey();
  m_oldFont = tm.fontFamilySetting();
  m_oldSize = tm.fontSize();
  m_oldAppearance = tm.appearanceMode();

  createDialogs();
  auto* top = createAppearanceRows();
  auto* columns = new QHBoxLayout;
  columns->addLayout(createSchemeColumn(), 2);
  columns->addLayout(createColorColumn(), 3);
  columns->addLayout(createPreviewColumn(), 5);
  auto* layout = new QVBoxLayout(this);
  layout->addLayout(top);
  layout->addLayout(columns, 1);
  connectControls();
  reload(m_oldKey);
}

// The dialogs the buttons ask with (tests replace them).
void ThemesPage::createDialogs() {
  askName = [this](const QString& title, const QString& label, const QString& value) {
    bool ok = false;
    const QString n = QInputDialog::getText(this, title, label, QLineEdit::Normal, value, &ok);
    return ok ? n : QString();
  };
  askImportFile = [this] {
    return QFileDialog::getOpenFileName(this, tr("Import Color Scheme"), QDir::homePath(), tr("Color scheme (*.json)"));
  };
  askExportFile = [this](const QString& suggested) {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return QFileDialog::getSaveFileName(this, tr("Export Color Scheme"), dir + "/" + suggested + ".json",
                                        tr("Color scheme (*.json)"));
  };
  askColor = [this](const QColor& initial) { return QColorDialog::getColor(initial, this, tr("Choose Color")); };
  askYesNo = [this](const QString& q) { return QMessageBox::question(this, tr("Color Schemes"), q) == QMessageBox::Yes; };
  showError = [this](const QString& m) { QMessageBox::warning(this, tr("Color Schemes"), m); };
}

QPushButton* ThemesPage::createButton(const char* name, const QString& text) {
  auto* b = new QPushButton(text, this);
  b->setObjectName(name);
  return b;
}

QFormLayout* ThemesPage::createAppearanceRows() {
  auto* top = new QFormLayout;
  m_appearance = new QComboBox(this);
  m_appearance->setObjectName("comboAppearance");
  m_appearance->addItem(tr("Follow macOS"), int(ThemeManager::AppearanceMode::System));
  m_appearance->addItem(tr("Light"), int(ThemeManager::AppearanceMode::Light));
  m_appearance->addItem(tr("Dark"), int(ThemeManager::AppearanceMode::Dark));
  m_appearance->addItem(tr("As the color scheme is made for"), int(ThemeManager::AppearanceMode::Scheme));
  m_appearance->setCurrentIndex(m_appearance->findData(int(m_oldAppearance)));
  top->addRow(tr("Appearance:"), m_appearance);

  m_font = new QComboBox(this);
  m_font->setObjectName("comboEditorFont");
  m_font->addItem(tr("The color scheme's font"), QString());
  m_font->addItem(tr("C64 (from the character ROM)"), QString(ThemeManager::kC64Font));
  for (const QString& f : QFontDatabase::families())
    if (QFontDatabase::isFixedPitch(f) && !f.startsWith('.') && f != ThemeManager::c64FontFamily()) m_font->addItem(f, f);
  int fi = m_font->findData(m_oldFont);
  if (fi < 0) {
    m_font->addItem(m_oldFont, m_oldFont);   // a font that is not installed any more
    fi = m_font->count() - 1;
  }
  m_font->setCurrentIndex(fi);
  m_fontSize = new QSpinBox(this);
  m_fontSize->setObjectName("spinEditorFontSize");
  m_fontSize->setRange(8, 48);
  m_fontSize->setValue(m_oldSize);
  m_fontSize->setSuffix(tr(" pt"));
  m_fontSize->setToolTip(tr("The C64 font uses whole C64 pixels: 8, 16, 24 … screen pixels per character"));
  auto* fontRow = new QHBoxLayout;
  fontRow->addWidget(m_font, 1);
  fontRow->addWidget(m_fontSize);
  top->addRow(tr("Editor font:"), fontRow);
  return top;
}

QLayout* ThemesPage::createSchemeColumn() {
  m_list = new QListWidget(this);
  m_list->setObjectName("listSchemes");
  m_list->setMinimumWidth(200);
  m_duplicate = createButton("buttonDuplicateScheme", tr("Duplicate"));
  m_rename = createButton("buttonRenameScheme", tr("Rename…"));
  m_delete = createButton("buttonDeleteScheme", tr("Delete"));
  m_import = createButton("buttonImportScheme", tr("Import…"));
  m_export = createButton("buttonExportScheme", tr("Export…"));
  auto* buttons = new QGridLayout;
  buttons->addWidget(m_duplicate, 0, 0);
  buttons->addWidget(m_rename, 0, 1);
  buttons->addWidget(m_delete, 0, 2);
  buttons->addWidget(m_import, 1, 0);
  buttons->addWidget(m_export, 1, 1);
  auto* left = new QVBoxLayout;
  left->addWidget(new QLabel(tr("Color scheme:"), this));
  left->addWidget(m_list, 1);
  left->addLayout(buttons);
  return left;
}

QLayout* ThemesPage::createColorColumn() {
  m_roles = new QTreeWidget(this);
  m_roles->setObjectName("listColorRoles");
  m_roles->setHeaderHidden(true);
  m_roles->setRootIsDecorated(true);
  m_roles->setMinimumWidth(240);
  m_color = createButton("buttonPickColor", tr("Color…"));
  m_bold = new QCheckBox(tr("Bold"), this);
  m_bold->setObjectName("checkRoleBold");
  m_italic = new QCheckBox(tr("Italic"), this);
  m_italic->setObjectName("checkRoleItalic");
  m_hint = new QLabel(this);
  m_hint->setObjectName("labelSchemeHint");
  m_hint->setWordWrap(true);
  m_contrast = new QLabel(this);
  m_contrast->setObjectName("labelContrast");
  m_contrast->setWordWrap(true);
  auto* styleRow = new QHBoxLayout;
  styleRow->addWidget(m_color);
  styleRow->addWidget(m_bold);
  styleRow->addWidget(m_italic);
  styleRow->addStretch();
  auto* middle = new QVBoxLayout;
  middle->addWidget(new QLabel(tr("Colors:"), this));
  middle->addWidget(m_roles, 1);
  middle->addLayout(styleRow);
  middle->addWidget(m_hint);
  return middle;
}

// The real editor, with a breakpoint, the debugger's line, an error and a search hit.
QLayout* ThemesPage::createPreviewColumn() {
  m_asm = new CodeEditor(this);
  m_asm->setObjectName("previewAsm");
  m_asm->setSourceText(kSampleAsm, false);
  m_asm->setReadOnly(true);
  m_asm->setMinimapVisible(false);
  m_asm->setBreakpointLines({7});
  m_asm->setExecutionLine(8);
  m_asm->setErrorLines({10});
  m_asm->setSearchMatches({{int(QString(kSampleAsm).indexOf("BORDER\n")), 6}});
  m_asm->goToLine(5);
  m_basic = new CodeEditor(this);
  m_basic->setObjectName("previewBasic");
  m_basic->setSourceText(kSampleBasic, true);
  m_basic->setReadOnly(true);
  m_basic->setMinimapVisible(false);
  m_basic->setMaximumHeight(110);
  auto* preview = new QVBoxLayout;
  preview->addWidget(new QLabel(tr("Preview:"), this));
  preview->addWidget(m_asm, 3);
  preview->addWidget(m_basic, 1);
  preview->addWidget(m_contrast);
  return preview;
}

void ThemesPage::connectControls() {
  connect(m_appearance, &QComboBox::currentIndexChanged, this, [this] {
    if (m_loading) return;
    ThemeManager::instance().setAppearanceMode(ThemeManager::AppearanceMode(m_appearance->currentData().toInt()));
    previewSelected();
  });
  auto fontChanged = [this] {
    if (!m_loading) ThemeManager::instance().setFont(m_font->currentData().toString(), m_fontSize->value());
  };
  connect(m_font, &QComboBox::currentIndexChanged, this, fontChanged);
  connect(m_fontSize, &QSpinBox::valueChanged, this, fontChanged);
  connect(m_list, &QListWidget::currentRowChanged, this, &ThemesPage::selectionChanged);
  connect(m_roles, &QTreeWidget::currentItemChanged, this, &ThemesPage::roleChanged);
  connect(m_duplicate, &QPushButton::clicked, this, &ThemesPage::duplicate);
  connect(m_rename, &QPushButton::clicked, this, &ThemesPage::rename);
  connect(m_delete, &QPushButton::clicked, this, &ThemesPage::remove);
  connect(m_import, &QPushButton::clicked, this, &ThemesPage::importScheme);
  connect(m_export, &QPushButton::clicked, this, &ThemesPage::exportScheme);
  connect(m_color, &QPushButton::clicked, this, [this] {
    const QColor c = askColor(ThemeManager::qcolor(selectedScheme()[currentRole()].color));
    if (c.isValid()) editRole([&](Style& s) { s.color = ThemeManager::rgb(c); });
  });
  connect(m_bold, &QCheckBox::toggled, this, [this](bool on) {
    if (!m_loading) editRole([on](Style& s) { s.bold = on; });
  });
  connect(m_italic, &QCheckBox::toggled, this, [this](bool on) {
    if (!m_loading) editRole([on](Style& s) { s.italic = on; });
  });
}

void ThemesPage::reload(const QString& select) {
  m_loading = true;
  m_entries = ThemeManager::instance().schemes();
  m_list->clear();
  auto* autoItem = new QListWidgetItem(tr("Automatic (Light or Dark, as the appearance)"), m_list);
  autoItem->setData(kKeyRole, QStringLiteral("auto"));
  for (const auto& e : m_entries) {
    QString text = QString::fromStdString(e.scheme.name);
    if (e.custom()) text += tr("  (custom)");
    auto* item = new QListWidgetItem(swatch(ThemeManager::qcolor(e.scheme[Role::Background].color)), text, m_list);
    item->setData(kKeyRole, e.key);
    item->setToolTip(e.custom() ? e.path : tr("Built in"));
  }
  const QStringList problems = ThemeManager::instance().loadProblems();
  m_loading = false;
  if (!selectKey(select)) m_list->setCurrentRow(0);
  if (!problems.isEmpty()) m_hint->setText(tr("Some files in the themes folder have problems:\n%1").arg(problems.join('\n')));
}

QString ThemesPage::selectedKey() const {
  const auto* item = m_list->currentItem();
  return item ? item->data(kKeyRole).toString() : QStringLiteral("auto");
}

bool ThemesPage::selectKey(const QString& key) {
  for (int i = 0; i < m_list->count(); ++i)
    if (m_list->item(i)->data(kKeyRole).toString() == key) {
      m_list->setCurrentRow(i);
      return true;
    }
  return false;
}

Scheme ThemesPage::selectedScheme() const {
  const QString key = selectedKey();
  if (m_edited.contains(key)) return m_edited[key];
  for (const auto& e : m_entries)
    if (e.key == key) return e.scheme;
  return *builtIn(ThemeManager::instance().darkAppearance() ? "dark" : "light");
}

Role ThemesPage::currentRole() const {
  const auto* item = m_roles->currentItem();
  return item && item->data(0, kRoleRole).isValid() ? Role(item->data(0, kRoleRole).toInt()) : Role::Text;
}

void ThemesPage::selectionChanged() {
  if (m_loading) return;
  previewSelected();
  showRoles();
  updateButtons();
}

void ThemesPage::previewSelected() {
  // every open editor shows the selected scheme until OK or Cancel
  ThemeManager::instance().preview(selectedScheme());
  const auto problems = checkContrast(selectedScheme());
  if (problems.empty()) {
    m_contrast->setText(tr("✓ Every color has enough contrast to read."));
  } else {
    QStringList lines;
    for (std::size_t i = 0; i < std::min<std::size_t>(problems.size(), 4); ++i)
      lines << QString::fromStdString(problems[i].message);
    if (problems.size() > 4) lines << tr("… and %1 more").arg(problems.size() - 4);
    m_contrast->setText(tr("Hard to read (%1):\n%2").arg(problems.size()).arg(lines.join('\n')));
  }
}

QString ThemesPage::contrastText() const { return m_contrast->text(); }

void ThemesPage::showRoles() {
  const Role keep = currentRole();
  const Scheme s = selectedScheme();
  m_loading = true;
  m_roles->clear();
  QHash<QString, QTreeWidgetItem*> groups;
  QTreeWidgetItem* select = nullptr;
  for (int i = 0; i < kRoleCount; ++i) {
    const RoleInfo& ri = info(Role(i));
    QTreeWidgetItem*& g = groups[ri.group];
    if (!g) {
      g = new QTreeWidgetItem(m_roles, {tr(ri.group)});
      g->setFlags(Qt::ItemIsEnabled);
      g->setExpanded(true);
    }
    auto* item = new QTreeWidgetItem(g, {tr(ri.label)});
    item->setIcon(0, swatch(ThemeManager::qcolor(s.styles[std::size_t(i)].color)));
    item->setData(0, kRoleRole, i);
    if (Role(i) == keep) select = item;
  }
  m_loading = false;
  m_roles->setCurrentItem(select);
  roleChanged();
}

void ThemesPage::roleChanged() {
  if (m_loading) return;
  const Scheme s = selectedScheme();
  const bool custom = selectedKey().startsWith("file:");
  const Role r = currentRole();
  const bool text = info(r).text;
  m_loading = true;
  m_bold->setChecked(s[r].bold);
  m_italic->setChecked(s[r].italic);
  m_loading = false;
  m_color->setEnabled(custom);
  m_color->setIcon(swatch(ThemeManager::qcolor(s[r].color)));
  m_bold->setEnabled(custom && text);
  m_italic->setEnabled(custom && text);
  if (ThemeManager::instance().loadProblems().isEmpty())
    m_hint->setText(custom ? tr("Changes show in the preview and every open editor; OK keeps them.")
                           : tr("Built-in schemes can't be changed: Duplicate one to make your own."));
}

void ThemesPage::editRole(const std::function<void(Style&)>& change) {
  const QString key = selectedKey();
  if (!key.startsWith("file:")) return;
  Scheme s = selectedScheme();
  change(s[currentRole()]);
  m_edited[key] = s;
  // the swatch in the list
  if (auto* item = m_roles->currentItem()) item->setIcon(0, swatch(ThemeManager::qcolor(s[currentRole()].color)));
  if (auto* item = m_list->currentItem()) item->setIcon(swatch(ThemeManager::qcolor(s[Role::Background].color)));
  roleChanged();
  previewSelected();
}

bool ThemesPage::setRoleStyle(Role role, const Style& style) {
  if (!selectedKey().startsWith("file:")) return false;
  for (QTreeWidgetItemIterator it(m_roles); *it; ++it)
    if ((*it)->data(0, kRoleRole).isValid() && (*it)->data(0, kRoleRole).toInt() == int(role)) m_roles->setCurrentItem(*it);
  editRole([&](Style& s) { s = style; });
  return true;
}

void ThemesPage::updateButtons() {
  const QString key = selectedKey();
  const bool custom = key.startsWith("file:");
  m_duplicate->setEnabled(true);
  m_rename->setEnabled(custom);
  m_delete->setEnabled(custom);
  m_export->setEnabled(true);
}

void ThemesPage::duplicate() {
  Scheme s = selectedScheme();
  const QString name = ThemeManager::instance().freeName(tr("%1 copy").arg(QString::fromStdString(s.name)));
  s.name = name.toStdString();
  s.id = name.toStdString();
  s.builtIn = false;
  QString error;
  const QString key = ThemeManager::instance().saveCustom(s, &error);
  if (key.isEmpty()) {
    showError(tr("The copy couldn't be saved: %1").arg(error));
    return;
  }
  reload(key);
}

void ThemesPage::rename() {
  const QString key = selectedKey();
  if (!key.startsWith("file:")) return;
  Scheme s = selectedScheme();
  const QString name = askName(tr("Rename Color Scheme"), tr("Name:"), QString::fromStdString(s.name)).trimmed();
  if (name.isEmpty() || name == QString::fromStdString(s.name)) return;
  const QString fresh = ThemeManager::instance().freeName(name);
  if (fresh != name) {
    showError(tr("There is already a scheme called %1.").arg(name));
    return;
  }
  s.name = name.toStdString();
  s.id = name.toStdString();
  QString error;
  const QString newKey = ThemeManager::instance().saveCustom(s, &error);
  if (newKey.isEmpty()) {
    showError(tr("The scheme couldn't be renamed: %1").arg(error));
    return;
  }
  m_edited.remove(key);
  // the old file goes; the selection in use follows the new name
  const bool inUse = ThemeManager::instance().schemeKey() == key;
  QFile::remove(QDir(ThemeManager::themesDir()).filePath(key.mid(5) + ".json"));
  if (inUse) ThemeManager::instance().setSchemeKey(newKey);
  if (m_oldKey == key) m_oldKey = newKey;
  reload(newKey);
}

void ThemesPage::remove() {
  const QString key = selectedKey();
  if (!key.startsWith("file:")) return;
  if (!askYesNo(tr("Move the color scheme \"%1\" to the Trash?").arg(QString::fromStdString(selectedScheme().name)))) return;
  QString error;
  if (!ThemeManager::instance().removeCustom(key, &error)) {
    showError(error);
    return;
  }
  m_edited.remove(key);
  if (m_oldKey == key) m_oldKey = "auto";
  reload("auto");
}

void ThemesPage::importScheme() {
  const QString path = askImportFile();
  if (path.isEmpty()) return;
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) {
    showError(tr("%1 can't be read.").arg(path));
    return;
  }
  const QByteArray data = f.read(1 << 20);
  LoadResult r = fromJson(std::string_view(data.constData(), std::size_t(data.size())));
  if (!r.scheme) {
    showError(
        tr("%1 isn't a color scheme that can be used: %2").arg(QFileInfo(path).fileName(), QString::fromStdString(r.error)));
    return;
  }
  QString name = QString::fromStdString(r.scheme->name).trimmed();
  if (name.isEmpty()) name = QFileInfo(path).completeBaseName();
  name = ThemeManager::instance().freeName(name);
  r.scheme->name = name.toStdString();
  r.scheme->id = name.toStdString();
  QString error;
  const QString key = ThemeManager::instance().saveCustom(*r.scheme, &error);
  if (key.isEmpty()) {
    showError(tr("The scheme couldn't be saved: %1").arg(error));
    return;
  }
  reload(key);
  if (!r.warnings.empty()) {
    QStringList w;
    for (const auto& s : r.warnings) w << QString::fromStdString(s);
    m_hint->setText(tr("Imported, with notes:\n%1").arg(w.join('\n')));
  }
}

void ThemesPage::exportScheme() {
  const Scheme s = selectedScheme();
  const QString path = askExportFile(QString::fromStdString(s.name));
  if (path.isEmpty()) return;
  QSaveFile f(path);
  if (!f.open(QIODevice::WriteOnly)) {
    showError(f.errorString());
    return;
  }
  f.write(QByteArray::fromStdString(toJson(s)));
  if (!f.commit()) showError(f.errorString());
}

void ThemesPage::commit() {
  ThemeManager& tm = ThemeManager::instance();
  for (auto it = m_edited.cbegin(); it != m_edited.cend(); ++it) {
    QString error;
    if (tm.saveCustom(it.value(), &error).isEmpty()) showError(tr("%1 couldn't be saved: %2").arg(it.key().mid(5), error));
  }
  m_edited.clear();
  tm.clearPreview();
  tm.setSchemeKey(selectedKey());
}

void ThemesPage::revert() {
  ThemeManager& tm = ThemeManager::instance();
  m_edited.clear();
  tm.setFont(m_oldFont, m_oldSize);
  tm.setAppearanceMode(m_oldAppearance);
  tm.setSchemeKey(m_oldKey);
  tm.clearPreview();
}
