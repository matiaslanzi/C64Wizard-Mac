#pragma once
// Runtime variable monitoring on the Ultimate: reads the Watches dock's watches from the running
// C64 at a set interval. One poll asks for every watch at once; nearby addresses are merged into
// one readmem call (at most kMaxGap bytes apart), and a poll never starts while the last one is
// still on its way. Every poll's values can be added to a CSV file.

#include <QList>
#include <QObject>
#include <QString>

#include <functional>

class QTimer;
class WatchView;
namespace c64 {
class DebugInfo;
}
namespace ultimate {
class Client;
}

class UltimateWatchPoller : public QObject {
  Q_OBJECT
public:
  static constexpr int kMaxGap = 64;
  struct Range {
    quint16 start = 0;
    quint16 end = 0;   // inclusive
    bool operator==(const Range&) const = default;
  };
  // Merges ranges closer than maxGap bytes (the input in any order).
  static QList<Range> merge(QList<Range> ranges, int maxGap = kMaxGap);
  // One CSV line: "2026-12-13T07:01:02.123,value,..." (values with commas or quotes quoted).
  static QString csvLine(const QString& time, const QStringList& values);

  UltimateWatchPoller(ultimate::Client* client, WatchView* view, std::function<const c64::DebugInfo*()> labels,
                      QObject* parent = nullptr);
  void setInterval(int ms);
  void setLogFile(const QString& path);   // empty: no log
  void setRunning(bool on);
  bool running() const;
  void pollOnce();
  int polls() const { return m_polls; }

signals:
  void polled(bool ok, const QString& error);

private:
  void writeLog();
  ultimate::Client* m_client;
  WatchView* m_view;
  std::function<const c64::DebugInfo*()> m_labels;
  QTimer* m_timer = nullptr;
  QString m_log;
  QString m_logHeader;
  bool m_busy = false;
  int m_polls = 0;
};
