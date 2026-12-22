#pragma once
// REL (relative) files in the media manager: the "New REL File" dialog and the record editor.
//
// The record editor lists every record (number, the bytes in hex, the PETSCII) and shows the
// selected record in the byte editor's HexView, which overwrites in place, so a record keeps
// its length. Records can be appended (empty ones, $FF then zeros, as the drive makes them),
// and the whole file imported from or exported to a plain binary of fixed-size records.

#include "ExportPanel.hpp"

#include "c64core/BinaryIO.hpp"

#include <QDialog>

#include <functional>
#include <optional>

class HexView;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTreeWidget;

struct RelSpec {
  QString name;
  int recordLength = 64;
  int records = 10;
};

class NewRelDialog : public QDialog {
  Q_OBJECT
public:
  explicit NewRelDialog(int maxDataBlocks, int freeBlocks, QWidget* parent = nullptr);
  RelSpec spec() const;
  QLineEdit* nameEdit() const { return m_name; }
  QSpinBox* lengthBox() const { return m_length; }
  QSpinBox* countBox() const { return m_count; }
private:
  void updateSize();
  QLineEdit* m_name;
  QSpinBox* m_length;
  QSpinBox* m_count;
  QLabel* m_size;
  int m_freeBlocks;
};

class RelRecordDialog : public QDialog {
  Q_OBJECT
public:
  RelRecordDialog(const QString& fileName, int recordLength, const c64::Bytes& records, QWidget* parent = nullptr);

  int recordLength() const { return m_length; }
  int recordCount() const { return static_cast<int>(m_records.size() / static_cast<std::size_t>(m_length)); }
  const c64::Bytes& records() const { return m_records; }
  c64::Bytes record(int index) const;
  bool setRecord(int index, const c64::Bytes& bytes);   // padded with zeros / cut to the record length
  void appendRecords(int count);
  bool importFile(const QString& path, QString* error = nullptr);   // replaces every record
  bool exportFile(const QString& path, QString* error = nullptr) const;
  void selectRecord(int index);
  int currentRecord() const;

  QTreeWidget* recordList() const { return m_list; }
  HexView* recordView() const { return m_view; }

  // dialogs, replaceable for tests
  std::function<int()> askAppendCount;   // 0 = cancel
  std::function<QString()> chooseImportFile;
  std::function<ExportChoice()> chooseExportFile;
  std::function<void(const ExportChoice& choice)> exported;   // after Export… wrote the file (may be empty)

private:
  void refreshList();
  void refreshRow(int index);
  void showRecord(int index);
  int m_length;
  c64::Bytes m_records;
  QTreeWidget* m_list;
  HexView* m_view;
  QLabel* m_status;
  bool m_loading = false;
};
