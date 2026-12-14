// The TCP client for VICE's binary monitor (see ViceConnection.hpp).

#include "ViceConnection.hpp"

#include <QHostAddress>
#include <QtGlobal>

#include <cstdio>
#include <QTcpSocket>

using namespace c64::vice;

ViceConnection::ViceConnection(QObject* parent) : QObject(parent) {
  m_retry.setSingleShot(true);
  m_retry.setInterval(250);
  connect(&m_retry, &QTimer::timeout, this, &ViceConnection::tryConnect);
  m_clock.start();
  m_watchdog.setInterval(1000);
  connect(&m_watchdog, &QTimer::timeout, this, &ViceConnection::checkUnanswered);
  m_watchdog.start();
}

void ViceConnection::checkUnanswered() {
  if (!m_connected || m_warned) return;
  constexpr qint64 kLimitMs = 5000;
  for (auto it = m_pending.cbegin(); it != m_pending.cend(); ++it)
    if (m_clock.elapsed() - it->sentAt > kLimitMs) {
      m_warned = true;   // once, until VICE answers again
      emit protocolError(tr("VICE has not answered for %1 s (command 0x%2). If the debugger stays stuck, "
                            "stop debugging (Shift+F5) and start again.")
                             .arg(kLimitMs / 1000)
                             .arg(unsigned(it->command), 2, 16, QLatin1Char('0')));
      return;
    }
}

ViceConnection::~ViceConnection() { disconnectFromVice(); }

void ViceConnection::connectToVice(quint16 port, int timeoutMs, std::function<bool()> keepTrying) {
  disconnectFromVice();
  m_port = port;
  m_timeoutMs = timeoutMs;
  m_keepTrying = std::move(keepTrying);
  m_since.start();
  tryConnect();
}

void ViceConnection::tryConnect() {
  if (m_keepTrying && !m_keepTrying()) {
    emit connectFailed(tr("VICE exited before the monitor was reachable"));
    return;
  }
  if (m_since.elapsed() > m_timeoutMs) {
    emit connectFailed(tr("timed out connecting to VICE on port %1").arg(m_port));
    return;
  }
  if (m_socket) m_socket->deleteLater();
  m_socket = new QTcpSocket(this);
  m_socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
  connect(m_socket, &QTcpSocket::connected, this, [this] {
    m_connected = true;
    emit connected();
  });
  connect(m_socket, &QTcpSocket::readyRead, this, &ViceConnection::onReadyRead);
  connect(m_socket, &QTcpSocket::errorOccurred, this, [this, s = m_socket](QAbstractSocket::SocketError) {
    if (s != m_socket) return;
    if (!m_connected) m_retry.start();   // not listening yet: try again shortly
  });
  connect(m_socket, &QTcpSocket::disconnected, this, [this, s = m_socket] {
    if (s != m_socket || !m_connected) return;
    m_connected = false;
    m_pending.clear();
    emit disconnected();
  });
  m_socket->connectToHost(QHostAddress::LocalHost, m_port);
}

void ViceConnection::disconnectFromVice() {
  m_retry.stop();
  m_keepTrying = {};
  m_pending.clear();
  m_decoder.clear();
  const bool was = m_connected;
  m_connected = false;
  if (m_socket) {
    m_socket->disconnect(this);
    m_socket->abort();
    m_socket->deleteLater();
    m_socket = nullptr;
  }
  if (was) emit disconnected();
}

bool ViceConnection::isConnected() const { return m_connected; }

// C64W_VICE_TRACE=1 writes the monitor traffic to stderr (for diagnosing a stuck session).
static bool traceVice() {
  static const bool on = qEnvironmentVariable("C64W_VICE_TRACE") == "1";
  return on;
}

quint32 ViceConnection::send(Command command, const c64::Bytes& body, Callback onReply) {
  if (!m_connected) return 0;
  quint32 id = m_nextId++;
  if (id == kEventRequestId || id == 0) id = m_nextId = 1;
  m_pending.insert(id, {command, std::move(onReply), m_clock.elapsed()});
  const c64::Bytes wire = encodeRequest(id, command, body);
  if (traceVice()) std::fprintf(stderr, "vice> id %u cmd 0x%02x body %zu\n", id, unsigned(command), body.size());
  m_socket->write(reinterpret_cast<const char*>(wire.data()), static_cast<qint64>(wire.size()));
  return id;
}

void ViceConnection::onReadyRead() {
  const QByteArray data = m_socket->readAll();
  m_decoder.feed(reinterpret_cast<const std::uint8_t*>(data.constData()), static_cast<std::size_t>(data.size()));
  if (traceVice())
    std::fprintf(stderr, "vice< %lld bytes, %zu buffered\n", static_cast<long long>(data.size()), m_decoder.buffered());
  while (auto r = m_decoder.next()) dispatch(*r);
}

void ViceConnection::dispatch(const Response& r) {
  if (traceVice())
    std::fprintf(stderr, "vice< id %u type 0x%02x err %u body %zu\n", r.requestId, unsigned(r.type), unsigned(r.error),
                 r.body.size());
  if (r.api != kApiVersion) emit protocolError(tr("unexpected API version %1").arg(r.api));

  // register info is interesting whether it is an event or a reply
  if (r.responseType() == ResponseType::RegisterInfo && r.ok())
    if (auto regs = parseRegisterInfo(r.body)) emit registersReported(*regs);

  if (r.isEvent()) {
    switch (r.responseType()) {
      case ResponseType::Stopped:
        if (auto pc = parsePc(r.body)) emit stopped(*pc);
        break;
      case ResponseType::Resumed:
        if (auto pc = parsePc(r.body)) emit resumed(*pc);
        break;
      case ResponseType::Jam:
        if (auto pc = parsePc(r.body)) emit jammed(*pc);
        break;
      case ResponseType::CheckpointInfo:
        if (auto c = parseCheckpointInfo(r.body); c && c->hit) emit checkpointHit(*c);
        break;
      default:
        break;
    }
    return;
  }

  auto it = m_pending.find(r.requestId);
  if (it == m_pending.end()) return;
  if (m_warned) {
    m_warned = false;
    emit protocolError(tr("VICE answers again."));
  }
  const bool done = !r.ok() || r.responseType() == completingResponse(it->command) || r.responseType() == ResponseType::Invalid;
  Callback cb = done ? std::move(it->callback) : it->callback;
  if (done) m_pending.erase(it);
  if (!r.ok())
    emit protocolError(tr("VICE answered command 0x%1 with: %2")
                           .arg(r.type, 2, 16, QLatin1Char('0'))
                           .arg(QString::fromStdString(errorText(r.error))));
  if (cb) cb(r);
}
