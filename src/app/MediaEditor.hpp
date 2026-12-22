#pragma once
// Media manager for disk and tape images (*.d64, *.d71, *.d81, *.t64): the directory as the C64 lists it (PETSCII names in the
// C64 font when the character ROM bundled with the app is found), the disk name and ID, free blocks, and a map of every sector
// (free, header/BAM/directory, which file). Files can be added (button or drag from Finder), extracted (button or drag to
// Finder), deleted, renamed, moved, retyped, locked and validated; every change is one undo step. Run starts the disk (or one
// file of it) in VICE.
//
// Layout (nothing moves on hover or selection):
//   top:    actions
//   left:   disk header, directory, "blocks free"
//   right:  disk name / ID, format, the sector map and its legend

#include "DocumentEditor.hpp"
#include "RelEditor.hpp"

#include "c64core/Gcr.hpp"
#include "c64core/Media.hpp"
#include "c64core/Tape.hpp"

#include <QImage>
#include <QStyledItemDelegate>
#include <QTreeWidget>

#include <functional>
#include <memory>
#include <optional>

class QAction;
class QLabel;
class QLineEdit;
class QMenu;
class QGroupBox;
class QTemporaryDir;
class TapeMap;

// Draws PETSCII with the C64 character ROM (upper case / graphics set).
class PetsciiFont {
public:
  static const PetsciiFont& instance();
  bool isValid() const { return m_rom.size() == 4096; }
  // PETSCII bytes -> one 8x8 character each; reverse draws the inverted characters.
  QImage render(const c64::Bytes& petscii, QColor fg, QColor bg, bool reverse = false) const;
  static std::uint8_t screenCode(std::uint8_t petscii);
  // for tests: use this ROM (empty for none) instead of looking for VICE's
  static void overrideRom(const c64::Bytes& rom);
private:
  PetsciiFont();
  c64::Bytes m_rom;
};

// One directory line: blocks, "name", type. Text columns hold ASCII (for accessibility and
// tests); the delegate draws the PETSCII in kPetsciiRole.
class DirectoryList : public QTreeWidget {
  Q_OBJECT
public:
  static constexpr int kPetsciiRole = Qt::UserRole + 1;
  explicit DirectoryList(QWidget* parent = nullptr);
  std::function<QStringList(const QList<int>& rows)> exportForDrag;   // files written for a drag out
signals:
  void filesDropped(const QStringList& paths);
protected:
  void startDrag(Qt::DropActions supportedActions) override;
  void dragEnterEvent(QDragEnterEvent* e) override;
  void dragMoveEvent(QDragMoveEvent* e) override;
  void dropEvent(QDropEvent* e) override;
};

class PetsciiDelegate : public QStyledItemDelegate {
public:
  using QStyledItemDelegate::QStyledItemDelegate;
  void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
  QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};

// The sector map: one row per track, one cell per sector, colored by use.
class SectorMap : public QWidget {
  Q_OBJECT
public:
  explicit SectorMap(QWidget* parent = nullptr);
  void setMap(const std::vector<std::vector<int>>& map, int maxSectors);
  void setHighlight(const QList<int>& entries);   // directory indices drawn brighter
  void setNames(const QStringList& entryNames) { m_names = entryNames; }
  // G64 images: what reading each sector's GCR found (empty = no G64); bad sectors get a cross
  void setStatus(const std::vector<std::vector<c64::GcrStatus>>& status);
  static QColor errorColor() { return QColor(0xb0, 0x10, 0x40); }
  QColor colorFor(int use) const;
  int cellSize() const { return m_cell; }
  QPoint cellCenter(int track, int sector) const;   // track 1-based
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;
  QString describe(int track, int sector) const;
protected:
  void paintEvent(QPaintEvent*) override;
  bool event(QEvent* e) override;
private:
  std::vector<std::vector<int>> m_map;
  int m_maxSectors = 21;
  int m_cell = 8;
  QList<int> m_highlight;
  QStringList m_names;
  std::vector<std::vector<c64::GcrStatus>> m_status;
};

class MediaEditor : public DocumentEditor {
  Q_OBJECT
public:
  explicit MediaEditor(QWidget* parent = nullptr);
  ~MediaEditor() override;
  bool loadFile(const QString& path, QString* error = nullptr) override;

  bool isTape() const { return m_tape.has_value(); }
  // TAP images: the files are edited like a T64's; the tape panel shows the blocks and pulses
  // of the tape as loaded, or as it will be written once changed. Saving records a clean
  // standard tape (turbo blocks and damaged copies are not kept: confirmLossySave asks).
  bool isTap() const { return m_isTap; }
  const c64::TapeContents& tapeContents() const { return m_tapShownContents; }
  QTreeWidget* tapeBlockList() const { return m_blocks; }
  TapeMap* tapeMap() const { return m_tapeMap; }
  QList<int> blocksOfRow(int row) const;   // header and data blocks of a file of a TAP
  std::function<bool(const QString& what)> confirmLossySave;
  // a copy of the image in another format: .tap from a disk or T64, .t64 from a TAP
  bool convertTo(const QString& path, QString* error = nullptr);
  std::function<QString(const QString& suggested)> chooseConvertPath;
  // G64 images: the sectors are decoded from the GCR stream into a D64 that is edited like any
  // other; saving encodes a clean standard G64 (protection, half tracks and damaged sectors are
  // not kept: confirmLossySave asks). The sector map marks sectors that failed to read and the
  // track list shows speed zone, length and sectors per track.
  bool isG64() const { return m_isG64; }
  const c64::G64Contents& g64Contents() const { return m_g64Shown; }
  QTreeWidget* g64TrackList() const { return m_tracks; }
  const std::optional<c64::CbmDisk>& disk() const { return m_disk; }
  const std::optional<c64::T64>& tape() const { return m_tape; }
  int entryCount() const;
  QString entryName(int row) const;   // ASCII
  QList<int> selectedRows() const;
  void selectRows(const QList<int>& rows);

  // the operations behind the actions (on the selected rows where they take any)
  int addFiles(const QStringList& paths);              // returns how many were added
  QStringList extractTo(const QString& directory);      // the files written
  bool deleteSelected();
  bool renameSelected(const QString& asciiName);
  bool moveSelected(bool up);
  bool setSelectedType(c64::CbmFileType type);
  bool setSelectedFlag(bool locked, bool value);          // locked, or closed when !locked
  bool setDiskName(const QString& name);
  bool setDiskId(const QString& id);
  QStringList validateDisk(bool repair);                // the problems found
  // Edit Bytes: a file's contents (with the load address for PRGs), and writing new contents
  // back as one undo step (same name, type, flags and directory position)
  std::optional<c64::Bytes> entryData(int row) const { return readRow(row); }
  c64::Bytes entryPetsciiName(int row) const;
  c64::CbmFileType entryType(int row) const;
  bool replaceEntryData(const c64::Bytes& petsciiName, const c64::Bytes& contents, QString* error = nullptr);
  // REL files (disks only): a new file of empty records, and new records for one (one undo step each)
  bool createRelFile(const RelSpec& spec, QString* error = nullptr);
  bool setRelRecords(int row, const c64::Bytes& records, QString* error = nullptr);
  int entryRecordLength(int row) const;   // 0 for anything but REL
  std::function<std::optional<RelSpec>()> askNewRel;
  std::function<std::optional<c64::Bytes>(const QString& name, int recordLength, const c64::Bytes& records)> editRecords;

  // dialogs, replaceable for tests
  std::function<QStringList()> chooseFilesToAdd;
  std::function<ExportChoice()> chooseExtractDirectory;
  std::function<QString(const QString& current)> askNewName;   // empty = cancel
  std::function<bool(const QString& report)> askRepair;       // validate found problems

  QAction* action(const char* name) const;
  DirectoryList* directoryList() const { return m_list; }
  SectorMap* sectorMap() const { return m_map; }

  // a file name for an entry on the host (name.prg, name.seq ...), safe for any file system
  static QString hostFileName(const c64::Bytes& petsciiName, c64::CbmFileType type);

signals:
  void runRequested(const QString& imagePath, const QString& fileName);   // empty name = whole disk
  // Run on Ultimate: one file (its bytes, a PRG) or, with an empty program, the whole disk
  // (mounted, then its first program run). Tapes: only a file.
  void runOnUltimateRequested(const QString& imagePath, const QByteArray& program, const QString& fileName);
  void editBytesRequested(int row);

protected:
  std::shared_ptr<Snapshot> snapshot() const override;
  void restore(const Snapshot& s) override;
  c64::Bytes serializeProject() const override;
  bool writeDocument(const QByteArray& bytes, QString* error) override;
  void refreshAll() override;

private:
  struct Row {
    c64::Bytes name;
    c64::CbmFileType type;
    bool locked = false, closed = true;
    int blocks = 0;
  };
  std::vector<Row> rows() const;
  std::optional<c64::Bytes> readRow(int row) const;
  c64::Bytes uniqueName(const c64::Bytes& wanted) const;
  bool hasName(const c64::Bytes& name, int except = -1) const;
  void updateActions();
  void showTypeMenu();
  void runSelected(bool wholeDisk);
  void runSelectedOnUltimate();

  void refreshTape();
  std::vector<c64::TapeProgram> tapeFiles() const;
  void loadTap(const c64::Tap& tap);
  void refreshG64();

  std::optional<c64::CbmDisk> m_disk;
  std::optional<c64::T64> m_tape;
  bool m_isTap = false;
  int m_tapVersion = 1;
  c64::Tap m_tapLoaded, m_tapShown;
  c64::TapeContents m_tapLoadedContents, m_tapShownContents;
  QGroupBox* m_diskBox = nullptr;
  QGroupBox* m_tapeBox = nullptr;
  bool m_isG64 = false;
  c64::G64Contents m_g64Loaded, m_g64Shown;
  QGroupBox* m_g64Box = nullptr;
  QTreeWidget* m_tracks = nullptr;
  TapeMap* m_tapeMap = nullptr;
  QTreeWidget* m_blocks = nullptr;
  QLabel* m_tapeLegend = nullptr;
  std::unique_ptr<QTemporaryDir> m_runDir;
  DirectoryList* m_list = nullptr;
  SectorMap* m_map = nullptr;
  QLabel* m_header = nullptr;      // 0 "NAME" ID 2A
  QLabel* m_footer = nullptr;      // 664 BLOCKS FREE.
  QLabel* m_format = nullptr;
  QLabel* m_legend = nullptr;
  QLineEdit* m_name = nullptr;
  QLineEdit* m_id = nullptr;
  QWidget* m_mapBox = nullptr;
  std::unique_ptr<QTemporaryDir> m_dragDir;
};
