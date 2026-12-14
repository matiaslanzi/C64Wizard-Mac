// Remote control of Retro Debugger through its WebSocket server (see RetroDebuggerLink.hpp).

#include "RetroDebuggerLink.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimer>
#include <QRandomGenerator>
#include <QTcpSocket>

RetroDebuggerLink::RetroDebuggerLink(QObject* parent) : QObject(parent) {
  m_retry = new QTimer(this);
  m_retry->setSingleShot(true);
  connect(m_retry, &QTimer::timeout, this, &RetroDebuggerLink::tryOpen);
}

RetroDebuggerLink::~RetroDebuggerLink() { close(); }

void RetroDebuggerLink::connectTo(quint16 port, int timeoutMs, std::function<bool()> keepTrying) {
  close();
  m_port = port;
  m_deadline = QDateTime::currentMSecsSinceEpoch() + timeoutMs;
  m_keepTrying = std::move(keepTrying);
  tryOpen();
}

void RetroDebuggerLink::tryOpen() {
  if (m_socket) {
    m_socket->disconnect(this);
    m_socket->abort();
    m_socket->deleteLater();
  }
  m_in.clear();
  m_message.clear();
  m_upgraded = false;
  m_socket = new QTcpSocket(this);
  connect(m_socket, &QTcpSocket::connected, this, [this] {
    QByteArray key(16, Qt::Uninitialized);
    for (auto& c : key) c = static_cast<char>(QRandomGenerator::global()->bounded(256));
    m_socket->write(QString("GET /stream HTTP/1.1\r\nHost: 127.0.0.1:%1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                            "Sec-WebSocket-Key: %2\r\nSec-WebSocket-Version: 13\r\n\r\n")
                        .arg(m_port)
                        .arg(QString::fromLatin1(key.toBase64()))
                        .toLatin1());
  });
  connect(m_socket, &QTcpSocket::readyRead, this, &RetroDebuggerLink::onReadyRead);
  auto gone = [this] {
    if (m_connected) {
      m_connected = false;
      m_pending.clear();
      emit disconnected();
      return;
    }
    // not up yet: try again until the time is up
    const bool more = QDateTime::currentMSecsSinceEpoch() < m_deadline && (!m_keepTrying || m_keepTrying());
    if (more) m_retry->start(300);
    else emit connectFailed();
  };
  connect(m_socket, &QTcpSocket::disconnected, this, gone);
  connect(m_socket, &QTcpSocket::errorOccurred, this, [this, gone](QAbstractSocket::SocketError) {
    if (m_socket->state() == QAbstractSocket::UnconnectedState) gone();
  });
  m_socket->connectToHost(QStringLiteral("127.0.0.1"), m_port);
}

void RetroDebuggerLink::onReadyRead() {
  m_in += m_socket->readAll();
  if (!m_upgraded) {
    const qsizetype end = m_in.indexOf("\r\n\r\n");
    if (end < 0) return;
    const QByteArray head = m_in.left(end);
    m_in.remove(0, end + 4);
    if (!head.startsWith("HTTP/1.1 101")) {
      m_socket->abort();   // not a WebSocket server: counts as not reachable
      return;
    }
    m_upgraded = true;
    m_connected = true;
    emit connected();
  }
  Frame f;
  while (m_socket && decodeFrame(m_in, f)) {
    switch (f.opcode) {
      case 0x0:   // continuation
      case 0x1:   // text
      case 0x2:   // binary
        m_message += f.payload;
        if (f.fin) {
          const QByteArray whole = std::exchange(m_message, {});
          onMessage(whole);
        }
        break;
      case 0x8:
        sendFrame(0x8, {});
        m_socket->disconnectFromHost();
        return;   // close
      case 0x9:
        sendFrame(0xA, f.payload);
        break;                            // ping -> pong
      default:
        break;
    }
  }
}

QByteArray RetroDebuggerLink::encodeFrame(int opcode, const QByteArray& payload, quint32 mask) {
  QByteArray out;
  out.append(static_cast<char>(0x80 | (opcode & 0x0f)));
  const quint64 n = static_cast<quint64>(payload.size());
  if (n < 126) {
    out.append(static_cast<char>(0x80 | n));
  } else if (n < 65536) {
    out.append(static_cast<char>(0x80 | 126));
    out.append(static_cast<char>(n >> 8));
    out.append(static_cast<char>(n));
  } else {
    out.append(static_cast<char>(0x80 | 127));
    for (int i = 7; i >= 0; --i) out.append(static_cast<char>(n >> (8 * i)));
  }
  const char m[4] = {static_cast<char>(mask >> 24), static_cast<char>(mask >> 16), static_cast<char>(mask >> 8),
                     static_cast<char>(mask)};
  out.append(m, 4);
  for (qsizetype i = 0; i < payload.size(); ++i) out.append(static_cast<char>(payload[i] ^ m[i % 4]));
  return out;
}

bool RetroDebuggerLink::decodeFrame(QByteArray& buf, Frame& out) {
  if (buf.size() < 2) return false;
  const auto b0 = static_cast<quint8>(buf[0]), b1 = static_cast<quint8>(buf[1]);
  quint64 n = b1 & 0x7f;
  qsizetype pos = 2;
  if (n == 126) {
    if (buf.size() < 4) return false;
    n = (static_cast<quint8>(buf[2]) << 8) | static_cast<quint8>(buf[3]);
    pos = 4;
  } else if (n == 127) {
    if (buf.size() < 10) return false;
    n = 0;
    for (int i = 0; i < 8; ++i) n = (n << 8) | static_cast<quint8>(buf[2 + i]);
    pos = 10;
  }
  const bool masked = b1 & 0x80;
  const qsizetype maskPos = pos;
  if (masked) pos += 4;
  if (buf.size() < pos || static_cast<quint64>(buf.size() - pos) < n) return false;
  out.fin = b0 & 0x80;
  out.opcode = b0 & 0x0f;
  out.payload = buf.mid(pos, static_cast<qsizetype>(n));
  if (masked)
    for (qsizetype i = 0; i < out.payload.size(); ++i) out.payload[i] = static_cast<char>(out.payload[i] ^ buf[maskPos + i % 4]);
  buf.remove(0, pos + static_cast<qsizetype>(n));
  return true;
}

void RetroDebuggerLink::sendFrame(int opcode, const QByteArray& payload) {
  if (m_socket) m_socket->write(encodeFrame(opcode, payload, QRandomGenerator::global()->generate()));
}

void RetroDebuggerLink::close() {
  m_retry->stop();
  const bool was = m_connected;
  m_connected = false;
  if (m_socket) {
    m_socket->disconnect(this);
    if (m_upgraded) sendFrame(0x8, {});
    m_socket->disconnectFromHost();
    m_socket->deleteLater();
    m_socket = nullptr;
  }
  m_pending.clear();   // answers that will never come: their callers are told nothing
  if (was) emit disconnected();
}

static bool traceOn() {
  static const bool on = qEnvironmentVariableIsSet("C64W_RETRO_TRACE");
  return on;
}

void RetroDebuggerLink::call(const QString& fn, const QJsonObject& params, Reply done, const QByteArray& binary) {
  if (!m_connected) {
    if (done) done(0, {}, {});
    return;
  }
  const QString token = QStringLiteral("c64w") + QString::number(m_next++);
  QJsonObject req;
  req["fn"] = fn.startsWith("server/") ? fn : "c64/" + fn;
  req["token"] = token;
  req["params"] = params;
  m_pending.insert(token, std::move(done));
  QByteArray data = QJsonDocument(req).toJson(QJsonDocument::Compact);
  if (traceOn()) qInfo("retro -> %s", data.constData());
  if (!binary.isNull()) {
    data.append('\0');
    data.append(binary);
    sendFrame(0x2, data);
  } else {
    sendFrame(0x1, data);
  }
}

void RetroDebuggerLink::onMessage(const QByteArray& message) {
  if (traceOn()) qInfo("retro <- %s", message.left(300).constData());
  const qsizetype nul = message.indexOf('\0');
  const QByteArray json = nul >= 0 ? message.left(nul) : message;
  const QByteArray binary = nul >= 0 ? message.mid(nul + 1) : QByteArray();
  const QJsonObject o = QJsonDocument::fromJson(json).object();
  if (o.contains("event")) {
    emit eventReceived(o.value("event").toString(), o);
    return;
  }
  const QString token = o.value("token").toVariant().toString();
  const auto it = m_pending.find(token);
  if (it == m_pending.end()) return;
  Reply done = std::move(it.value());
  m_pending.erase(it);
  if (done) done(o.value("status").toInt(), o.value("result").toObject(), binary);
}

namespace {
QString settingsFolder(const QString& folder) { return folder.isEmpty() ? QDir::homePath() + "/Library/RetroDebugger" : folder; }
const QRegularExpression kServerLine(R"(^(\s*)RunDebuggerServerWebSockets\s*:\s*(\w+)\s*$)", QRegularExpression::MultilineOption);
const QRegularExpression kPortLine(R"(^\s*RunDebuggerServerWebSocketsPort\s*:\s*(\d+)\s*$)", QRegularExpression::MultilineOption);
}  // namespace

RetroDebuggerLink::Settings RetroDebuggerLink::readSettings(const QString& folder) {
  Settings s;
  QFile f(settingsFolder(folder) + "/settings.hjson");
  if (!f.open(QIODevice::ReadOnly)) return s;
  s.file = f.fileName();
  const QString text = QString::fromUtf8(f.readAll());
  if (const auto m = kServerLine.match(text); m.hasMatch()) s.serverOn = m.captured(2) == "true";
  if (const auto m = kPortLine.match(text); m.hasMatch()) {
    const int p = m.captured(1).toInt();
    if (p > 0 && p < 65536) s.port = static_cast<quint16>(p);
  }
  return s;
}

bool RetroDebuggerLink::turnServerOn(const QString& folder, QString* note) {
  const QString path = settingsFolder(folder) + "/settings.hjson";
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) {
    if (note) *note = QObject::tr("Retro Debugger has no settings file yet (%1): start it once, then debug again.").arg(path);
    return false;
  }
  const QByteArray before = f.readAll();
  f.close();
  QString text = QString::fromUtf8(before);
  if (const auto m = kServerLine.match(text); m.hasMatch()) {
    if (m.captured(2) == "true") return true;
    text.replace(m.capturedStart(), m.capturedLength(), m.captured(1) + "RunDebuggerServerWebSockets: true");
  } else {
    const qsizetype close = text.lastIndexOf('}');
    if (close < 0) return false;
    text.insert(close, "  RunDebuggerServerWebSockets: true\n");
  }
  const QString backup = path + ".before-c64wizard";
  if (!QFile::exists(backup)) QFile::copy(path, backup);
  QSaveFile out(path);
  if (!out.open(QIODevice::WriteOnly)) return false;
  out.write(text.toUtf8());
  if (!out.commit()) return false;
  if (note) *note = QObject::tr("Turned on Retro Debugger's WebSockets server in %1 (the old file is %2).").arg(path, backup);
  return true;
}
