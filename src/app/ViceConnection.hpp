#pragma once
// TCP client for VICE's binary monitor: retries until VICE is listening, matches
// responses to requests by id and turns events into signals.

#include "c64core/ViceMonitor.hpp"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <functional>
#include <vector>

class QTcpSocket;

class ViceConnection : public QObject {
  Q_OBJECT
public:
  using Callback = std::function<void(const c64::vice::Response&)>;

  explicit ViceConnection(QObject* parent = nullptr);
  ~ViceConnection() override;

  // Keeps trying to connect until timeoutMs passes or keepTrying() returns false.
  void connectToVice(quint16 port, int timeoutMs, std::function<bool()> keepTrying = {});
  void disconnectFromVice();
  bool isConnected() const;

  // Sends a command; onReply runs for every response with this request id (checkpoint list
  // sends several), the last one being the completing response or an error.
  quint32 send(c64::vice::Command command, const c64::Bytes& body = {}, Callback onReply = {});

signals:
  void connected();
  void connectFailed(const QString& reason);
  void disconnected();
  void stopped(quint16 pc);
  void resumed(quint16 pc);
  void jammed(quint16 pc);
  void registersReported(const std::vector<c64::vice::RegisterValue>& values);
  void checkpointHit(const c64::vice::CheckpointInfo& info);
  void protocolError(const QString& message);

private:
  void tryConnect();
  void onReadyRead();
  void dispatch(const c64::vice::Response& r);

  struct Pending {
    c64::vice::Command command;
    Callback callback;
    qint64 sentAt = 0;   // m_clock ms
  };
  void checkUnanswered();

  QTcpSocket* m_socket = nullptr;
  c64::vice::ResponseDecoder m_decoder;
  QHash<quint32, Pending> m_pending;
  quint32 m_nextId = 1;
  quint16 m_port = 0;
  int m_timeoutMs = 0;
  QElapsedTimer m_since;
  QTimer m_retry;
  QTimer m_watchdog;       // reports requests VICE leaves unanswered
  QElapsedTimer m_clock;
  bool m_warned = false;
  std::function<bool()> m_keepTrying;
  bool m_connected = false;
};
