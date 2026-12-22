#pragma once
// Media manager for disk and tape images (*.d64, *.d71, *.d81, *.t64): the directory as the C64 lists it (PETSCII names in the
// C64 font when VICE's character ROM is found), the disk name and ID, free blocks, and a map of every sector
// (free, header/BAM/directory, which file). Files can be added (button or drag from Finder), extracted (button or drag to
// Finder), deleted, renamed, moved, retyped, locked and validated; every change is one undo step. Run starts the disk (or one
// file of it) in VICE.
//
// Layout (nothing moves on hover or selection):
//   top:    actions
//   left:   disk header, directory, "blocks free"
//   right:  disk name / ID, format, the sector map and its legend

#include "DirectoryList.hpp"
#include "DocumentEditor.hpp"
#include "RelEditor.hpp"
#include "SectorMap.hpp"

#include "c64core/Gcr.hpp"
#include "c64core/Media.hpp"
#include "c64core/Tape.hpp"

#include <functional>
#include <memory>
#include <optional>

class QAction;
class QLabel;
class QLineEdit;
class QMenu;
class QGroupBox;
class QTemporaryDir;
class QVBoxLayout;
class TapeMap;
namespace gfx {
class ToolRow;
}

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
  // the parts of the window, made once by the constructor
  QAction* addAction(const char* name, const QString& text, const QString& tip, void (MediaEditor::*command)(),
                     const QKeySequence& key = {});
  void createActions();
  QWidget* createDirectory();
  QGroupBox* createDiskBox();
  QGroupBox* createSectorBox();
  QGroupBox* createTapeBox();
  QGroupBox* createG64Box();
  void connectDirectory();
  void createDialogs();

  // the actions that ask or report something first
  void onAddFiles() { addFiles(chooseFilesToAdd()); }
  void onExtract();
  void onDelete() { deleteSelected(); }
  void onRename();
  void onEditBytes();
  void onMoveUp() { moveSelected(true); }
  void onMoveDown() { moveSelected(false); }
  void onValidate();
  void onNewRel();
  void onRecords();
  void onRunFile() { runSelected(false); }
  void onRunDisk() { runSelected(true); }
  void onConvert() { convertAndReport(m_isTap ? ".t64" : ".tap"); }
  void onSaveDisk() { convertAndReport(m_isG64 ? ".d64" : ".g64"); }
  void convertAndReport(const QString& extension);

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

  gfx::ToolRow* m_tools = nullptr;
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
  QGroupBox* m_mapBox = nullptr;
  std::unique_ptr<QTemporaryDir> m_dragDir;
};
