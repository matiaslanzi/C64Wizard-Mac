// Polling the Watches on the Ultimate (see UltimateWatch.hpp).

#include "UltimateWatch.hpp"

#include "DebugDocks.hpp"
#include "UltimateClient.hpp"

#include "c64core/DebugInfo.hpp"

#include <QDateTime>
#include <QFile>
#include <QTextStream>
#include <QTimer>
#include <QTreeWidget>

#include <algorithm>
#include <memory>

QList<UltimateWatchPoller::Range> UltimateWatchPoller::merge(QList<Range> ranges, int maxGap) {
  std::sort(ranges.begin(), ranges.end(), [](const Range& a, const Range& b) { return a.start < b.start; });
  QList<Range> out;
  for (const Range& r : ranges) {
    if (!out.isEmpty() && int(r.start) <= int(out.last().end) + maxGap + 1) out.last().end = std::max(out.last().end, r.end);
    else out.append(r);
  }
  return out;
}

QString UltimateWatchPoller::csvLine(const QString& time, const QStringList& values) {
  QStringList cells{time};
  for (QString v : values) {
    if (v.contains(',') || v.contains('"') || v.contains('\n')) v = '"' + v.replace('"', "\"\"") + '"';
    cells << v;
  }
  return cells.join(',');
}

UltimateWatchPoller::UltimateWatchPoller(ultimate::Client* client, WatchView* view, std::function<const c64::DebugInfo*()> labels,
                                         QObject* parent)
    : QObject(parent), m_client(client), m_view(view), m_labels(std::move(labels)) {
  m_timer = new QTimer(this);
  m_timer->setInterval(500);
  connect(m_timer, &QTimer::timeout, this, &UltimateWatchPoller::pollOnce);
}

void UltimateWatchPoller::setInterval(int ms) { m_timer->setInterval(std::max(50, ms)); }
void UltimateWatchPoller::setLogFile(const QString& path) {
  m_log = path;
  m_logHeader.clear();
}
bool UltimateWatchPoller::running() const { return m_timer->isActive(); }

void UltimateWatchPoller::setRunning(bool on) {
  if (on) {
    m_timer->start();
    pollOnce();
  } else {
    m_timer->stop();
  }
}

void UltimateWatchPoller::pollOnce() {
  if (m_busy || m_view->watches().empty()) return;   // throttled: the last poll is still on its way
  struct Ask {
    quint16 start, end;
    std::function<void(const QByteArray&)> done;
  };
  std::vector<Ask> asks;
  m_view->refresh([&asks](quint16 s, quint16 e,
                          std::function<void(const QByteArray&)> done) { asks.push_back({s, e, std::move(done)}); },
                  m_labels ? m_labels() : nullptr);
  if (asks.empty()) return;
  QList<Range> wanted;
  for (const auto& a : asks) wanted.append({a.start, a.end});
  const QList<Range> ranges = merge(wanted);
  m_busy = true;
  auto left = std::make_shared<int>(static_cast<int>(ranges.size()));
  auto failed = std::make_shared<QString>();
  auto shared = std::make_shared<std::vector<Ask>>(std::move(asks));
  for (const Range& range : ranges) {
    m_client->readMemory(range.start, range.end - range.start + 1, [this, range, left, failed, shared](const ultimate::Reply& r) {
      if (!r.ok) *failed = r.error;
      else
        for (auto& a : *shared)
          if (a.start >= range.start && a.end <= range.end) a.done(r.body.mid(a.start - range.start, a.end - a.start + 1));
      if (--*left > 0) return;
      m_busy = false;
      ++m_polls;
      if (failed->isEmpty()) writeLog();
      emit polled(failed->isEmpty(), *failed);
    });
  }
}

void UltimateWatchPoller::writeLog() {
  if (m_log.isEmpty()) return;
  QFile f(m_log);
  if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;
  QTextStream out(&f);
  QStringList names, values;
  for (std::size_t i = 0; i < m_view->watches().size(); ++i) {
    names << QString::fromStdString(m_view->watches()[i].name);
    values << m_view->valueText(static_cast<int>(i));
  }
  const QString header = csvLine("time", names);
  if (header != m_logHeader) {   // a new file, or the watches changed
    out << header << '\n';
    m_logHeader = header;
  }
  out << csvLine(QDateTime::currentDateTime().toString(Qt::ISODateWithMs), values) << '\n';
}
