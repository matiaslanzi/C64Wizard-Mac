#pragma once
// A fake Ultimate for the tests: a small HTTP/1.1 server (QTcpServer) that answers the REST
// calls C64Wizard makes, records every request (method, path, query, headers, body) and keeps
// 64K of C64 memory that writemem changes and readmem reads.
//
// It can ask for a password (403 without the right X-Password), answer a path with a given
// status, or never answer one (for timeouts).

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QSet>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>

#include <functional>

class FakeUltimate : public QObject {
public:
  struct Request {
    QByteArray method;
    QString path;    // "/v1/runners:run_prg"
    QUrlQuery query;
    QMap<QByteArray, QByteArray> headers;   // lower-case names
    QByteArray body;
  };

  QList<Request> requests;
  QString password;                    // non-empty: X-Password must match
  QHash<QString, int> statusFor;       // path -> HTTP status to answer (e.g. 404)
  QSet<QString> silent;                // paths never answered
  QByteArray memory = QByteArray(0x10000, '\0');
  QJsonObject info{{"product", "Ultimate 64"}, {"firmware_version", "3.12"}, {"fpga_version", "11F"}, {"core_version", "1.45"},
                   {"hostname", "TestU64"},    {"unique_id", "8D927F"},      {"errors", QJsonArray()}};
  bool keyboardEatsKeys = true;        // writing $C6 empties the buffer again (as the KERNAL would)
  std::function<void(const Request&)> onRequest;

  explicit FakeUltimate(QObject* parent = nullptr) : QObject(parent) {
    m_server.listen(QHostAddress::LocalHost, 0);
    connect(&m_server, &QTcpServer::newConnection, this, [this] {
      while (QTcpSocket* s = m_server.nextPendingConnection()) {
        connect(s, &QTcpSocket::readyRead, this, [this, s] { onData(s); });
        connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
      }
    });
  }
  quint16 port() const { return m_server.serverPort(); }
  QString host() const { return QString("http://127.0.0.1:%1").arg(port()); }
  int count(const QString& path) const {
    int n = 0;
    for (const auto& r : requests) n += r.path == path;
    return n;
  }
  const Request* last(const QString& path) const {
    for (auto it = requests.rbegin(); it != requests.rend(); ++it)
      if (it->path == path) return &*it;
    return nullptr;
  }

private:
  QTcpServer m_server;
  QHash<QTcpSocket*, QByteArray> m_buffers;

  void onData(QTcpSocket* s) {
    QByteArray& buf = m_buffers[s];
    buf += s->readAll();
    for (;;) {
      const qsizetype end = buf.indexOf("\r\n\r\n");
      if (end < 0) return;
      const QList<QByteArray> lines = buf.left(end).split('\n');
      Request r;
      const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
      r.method = first.value(0);
      const QUrl url(QString::fromLatin1(first.value(1)));
      r.path = url.path();
      r.query = QUrlQuery(url);
      for (qsizetype i = 1; i < lines.size(); ++i) {
        const QByteArray line = lines[i].trimmed();
        const qsizetype colon = line.indexOf(':');
        if (colon > 0) r.headers[line.left(colon).trimmed().toLower()] = line.mid(colon + 1).trimmed();
      }
      const qsizetype length = r.headers.value("content-length", "0").toLongLong();
      if (buf.size() < end + 4 + length) return;   // the body isn't all here yet
      r.body = buf.mid(end + 4, length);
      buf.remove(0, end + 4 + length);
      requests.append(r);
      if (onRequest) onRequest(r);
      answer(s, r);
    }
  }

  void reply(QTcpSocket* s, int status, const QByteArray& body, const QByteArray& type = "application/json") {
    QByteArray head = "HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Type: " + type +
                      "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: keep-alive\r\n\r\n";
    s->write(head + body);
  }
  void json(QTcpSocket* s, int status, const QJsonObject& o) {
    reply(s, status, QJsonDocument(o).toJson(QJsonDocument::Compact));
  }
  void errors(QTcpSocket* s, int status, const QString& e) { json(s, status, {{"errors", QJsonArray{e}}}); }

  void answer(QTcpSocket* s, const Request& r) {
    if (silent.contains(r.path)) return;
    if (!password.isEmpty() && r.headers.value("x-password") != password.toUtf8()) {
      reply(s, 403, {}, "text/plain");
      return;
    }
    if (statusFor.contains(r.path)) {
      errors(s, statusFor.value(r.path), "fake error");
      return;
    }
    const QJsonObject ok{{"errors", QJsonArray()}};
    if (r.path == "/v1/version") return json(s, 200, {{"version", "0.1"}, {"errors", QJsonArray()}});
    if (r.path == "/v1/info") return json(s, 200, info);
    if (r.path == "/v1/machine:readmem" && r.method == "GET") {
      bool okA = false;
      const uint a = r.query.queryItemValue("address").toUInt(&okA, 16);
      const int n = r.query.hasQueryItem("length") ? r.query.queryItemValue("length").toInt() : 256;
      if (!okA || n < 1 || a + uint(n) > 0x10000) return errors(s, 400, "bad address");
      return reply(s, 200, memory.mid(a, n), "application/octet-stream");
    }
    if (r.path == "/v1/machine:writemem") {
      bool okA = false;
      const uint a = r.query.queryItemValue("address").toUInt(&okA, 16);
      const QByteArray data = r.method == "PUT" ? QByteArray::fromHex(r.query.queryItemValue("data").toLatin1()) : r.body;
      if (!okA || (r.method == "PUT" && data.size() > 128) || a + uint(data.size()) > 0x10000) return errors(s, 400, "bad write");
      memory.replace(a, data.size(), data);
      if (keyboardEatsKeys && a == 0xc6) memory[0xc6] = 0;
      return json(s, 200, ok);
    }
    if (r.path == "/v1/runners:run_prg" && r.body.size() >= 2) {   // DMA load and run
      const uint load = uint(uchar(r.body[0])) | uint(uchar(r.body[1])) << 8;
      memory.replace(load, r.body.size() - 2, r.body.mid(2));
      return json(s, 200, ok);
    }
    if (r.path.startsWith("/v1/runners:") || r.path.startsWith("/v1/machine:") || r.path.startsWith("/v1/drives"))
      return json(s, 200, ok);
    errors(s, 404, "no such route");
  }
};
