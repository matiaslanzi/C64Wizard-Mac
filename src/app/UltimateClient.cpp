// The Ultimate's REST API client (see UltimateClient.hpp).

#include "UltimateClient.hpp"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrlQuery>

namespace ultimate {

namespace {

QString hex4(quint16 a) { return QString("%1").arg(a, 4, 16, QLatin1Char('0')).toUpper(); }

QString errorsOf(const QJsonObject& json) {
  QStringList out;
  for (const auto& e : json.value("errors").toArray())
    if (!e.toString().isEmpty()) out << e.toString();
  return out.join("; ");
}

}  // namespace

QString DeviceInfo::displayName() const {
  QString name = product.isEmpty() ? QStringLiteral("Ultimate") : product;
  if (!hostname.isEmpty() && hostname != product) name += QString(" \"%1\"").arg(hostname);
  if (!firmware.isEmpty()) name += QString(" (firmware %1)").arg(firmware);
  else if (!apiVersion.isEmpty()) name += QString(" (REST API %1)").arg(apiVersion);
  return name;
}

DeviceInfo parseInfo(const QJsonObject& info, const QJsonObject& version) {
  DeviceInfo d;
  d.product = info.value("product").toString();
  d.firmware = info.value("firmware_version").toString();
  d.fpga = info.value("fpga_version").toString();
  d.core = info.value("core_version").toString();
  d.hostname = info.value("hostname").toString();
  d.apiVersion = version.value("version").toString();
  return d;
}

QString normalizeHost(const QString& input) {
  QString h = input.trimmed();
  if (h.isEmpty()) return {};
  if (!h.contains("://")) h = "http://" + h;
  while (h.endsWith('/')) h.chop(1);
  return h;
}

QString diskImageType(const QString& path) {
  const QString s = QFileInfo(path).suffix().toLower();
  static const QStringList types{"d64", "g64", "d71", "g71", "d81"};
  return types.contains(s) ? s : QString();
}

QByteArray toPetsciiKeys(const QString& text) {
  QByteArray out;
  for (QChar c : text) {
    const ushort u = c.unicode();
    if (u == '\n' || u == '\r') out += char(13);
    else if (u >= 'a' && u <= 'z') out += char(u - 'a' + 'A');   // both cases: the unshifted letters
    else if (u >= 0x20 && u < 0x7f) out += char(u);
  }
  return out;
}

QString hexBytes(const QByteArray& bytes) { return QString::fromLatin1(bytes.toHex()).toUpper(); }

QString Client::describe(ErrorKind kind, int status, const QString& host, const QString& path, const QString& detail) {
  const QString suffix = detail.isEmpty() ? QString() : QString(" (%1)").arg(detail);
  switch (kind) {
    case ErrorKind::None:
      return {};
    case ErrorKind::NotConfigured:
      return tr("No Ultimate is set. Enter its IP address in Preferences > Ultimate.");
    case ErrorKind::Unreachable:
      return tr("Can't reach the Ultimate at %1%2. Check that it is on and on this network, that its IP address "
                "in Preferences > Ultimate is right, and that remote control is on in its "
                "network settings.")
          .arg(host, suffix);
    case ErrorKind::Forbidden:
      return tr(
          "The Ultimate refused the password (HTTP 403). Enter its network password in Preferences > "
          "Ultimate.");
    case ErrorKind::NotSupported:
      return tr("The Ultimate doesn't support %1 (HTTP %2). It needs firmware 3.11 or newer for the REST API; "
                "some calls exist only on the Ultimate 64 / C64 Ultimate.%3")
          .arg(path)
          .arg(status)
          .arg(suffix);
    case ErrorKind::Timeout:
      return tr("The Ultimate at %1 didn't answer %2 in time.").arg(host, path);
    case ErrorKind::Http:
      return status ? tr("The Ultimate answered HTTP %1 to %2%3.").arg(status).arg(path, suffix)
                    : tr("The Ultimate reported a problem with %1%2.").arg(path, suffix);
  }
  return {};
}

Client::Client(QObject* parent) : QObject(parent), m_net(new QNetworkAccessManager(this)) {
  m_timeout = new QTimer(this);
  m_timeout->setSingleShot(true);
  connect(m_timeout, &QTimer::timeout, this, [this] {
    if (!m_current) return;
    m_timedOut = true;
    m_current->abort();
  });
  m_spacing = new QTimer(this);
  m_spacing->setSingleShot(true);
  connect(m_spacing, &QTimer::timeout, this, &Client::pump);
}

Client::~Client() {
  m_queue.clear();
  if (m_current) {
    m_current->disconnect(this);
    m_current->abort();
  }
}

void Client::setHost(const QString& host) { m_host = normalizeHost(host); }

QUrl Client::url(const QString& path, const QList<QPair<QString, QString>>& query) const {
  QUrl u(m_host + path);
  if (!query.isEmpty()) {
    QUrlQuery q;
    q.setQueryItems(query);
    u.setQuery(q);
  }
  return u;
}

void Client::enqueue(Request r) {
  if (m_host.isEmpty()) {
    Reply rep;
    rep.kind = ErrorKind::NotConfigured;
    rep.error = describe(rep.kind, 0, {}, r.path, {});
    if (r.done) QTimer::singleShot(0, this, [done = r.done, rep] { done(rep); });
    return;
  }
  const bool wasIdle = pending() == 0;
  m_queue.enqueue(std::move(r));
  if (wasIdle) emit busyChanged(true);
  if (!m_current && !m_spacing->isActive()) QTimer::singleShot(0, this, &Client::pump);
}

void Client::cancelPending() {
  QQueue<Request> dropped;
  dropped.swap(m_queue);
  for (auto& r : dropped) {
    Reply rep;
    rep.kind = ErrorKind::Http;
    rep.error = tr("Cancelled.");
    if (r.done) r.done(rep);
  }
  if (!m_current) emit busyChanged(false);
}

void Client::pump() {
  if (m_current || m_queue.isEmpty()) return;
  if (m_queue.head().isWrite && m_queue.head().spaced && m_minWriteIntervalMs > 0 && m_lastWrite.isValid()) {
    const qint64 wait = m_minWriteIntervalMs - m_lastWrite.elapsed();
    if (wait > 0) {
      m_spacing->start(static_cast<int>(wait));
      return;
    }
  }
  m_currentRequest = m_queue.dequeue();
  Request& r = *m_currentRequest;
  QNetworkRequest req(url(r.path, r.query));
  if (!m_password.isEmpty()) req.setRawHeader("X-Password", m_password.toUtf8());
  if (r.hasBody) req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArray("application/octet-stream"));
  m_timedOut = false;
  m_clock.start();
  if (r.isWrite) m_lastWrite.start();
  if (r.method == "GET") m_current = m_net->get(req);
  else if (r.method == "PUT") m_current = r.hasBody ? m_net->put(req, r.body) : m_net->put(req, QByteArray());
  else m_current = m_net->post(req, r.body);
  // uploads: one more second per 64 KB
  m_timeout->start(m_timeoutMs + static_cast<int>(r.body.size() / 65536) * 1000);
  QNetworkReply* reply = m_current;
  connect(reply, &QNetworkReply::finished, this, [this, reply] {
    m_timeout->stop();
    Reply rep;
    rep.elapsedMs = m_clock.elapsed();
    rep.bytesSent = m_currentRequest ? m_currentRequest->body.size() : 0;
    rep.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->isOpen()) rep.body = reply->readAll();
    const QString path = m_currentRequest ? m_currentRequest->path : QString();
    const QString ct = reply->header(QNetworkRequest::ContentTypeHeader).toString();
    if (ct.contains("json") || rep.body.startsWith('{')) {
      const QJsonDocument doc = QJsonDocument::fromJson(rep.body);
      if (doc.isObject()) rep.json = doc.object();
    }
    const QString detail = errorsOf(rep.json);
    if (m_timedOut) rep.kind = ErrorKind::Timeout;
    else if (rep.status == 403) rep.kind = ErrorKind::Forbidden;
    else if (rep.status == 404 || rep.status == 405 || rep.status == 501) rep.kind = ErrorKind::NotSupported;
    else if (rep.status >= 400) rep.kind = ErrorKind::Http;
    else if (reply->error() != QNetworkReply::NoError && rep.status == 0) rep.kind = ErrorKind::Unreachable;
    else if (!detail.isEmpty()) rep.kind = ErrorKind::Http;
    rep.ok = rep.kind == ErrorKind::None;
    if (!rep.ok)
      rep.error =
          describe(rep.kind, rep.status, m_host, path, rep.kind == ErrorKind::Unreachable ? reply->errorString() : detail);
    reply->deleteLater();
    finish(rep);
  });
}

void Client::finish(const Reply& rep) {
  Callback done = m_currentRequest ? m_currentRequest->done : Callback();
  m_currentRequest.reset();
  m_current = nullptr;
  emit replied(rep.ok, rep.error);
  if (done) done(rep);
  if (m_queue.isEmpty()) emit busyChanged(false);
  else pump();
}

// ---------------------------------------------------------------------- calls

void Client::version(Callback done) { enqueue({"GET", "/v1/version", {}, {}, false, false, std::move(done)}); }
void Client::info(Callback done) { enqueue({"GET", "/v1/info", {}, {}, false, false, std::move(done)}); }

void Client::identify(std::function<void(const Reply&, const DeviceInfo&)> done) {
  version([this, done](const Reply& v) {
    if (!v.ok) {
      done(v, {});
      return;
    }
    info([v, done](const Reply& i) {
      // older firmware may lack /v1/info: the version alone still identifies a REST API
      if (!i.ok && i.kind != ErrorKind::NotSupported) {
        done(i, {});
        return;
      }
      done(i.ok ? i : v, parseInfo(i.json, v.json));
    });
  });
}

void Client::runPrg(const QByteArray& prg, Callback done) {
  enqueue({"POST", "/v1/runners:run_prg", {}, prg, true, true, std::move(done)});
}
void Client::loadPrg(const QByteArray& prg, Callback done) {
  enqueue({"POST", "/v1/runners:load_prg", {}, prg, true, true, std::move(done)});
}
void Client::runCrt(const QByteArray& crt, Callback done) {
  enqueue({"POST", "/v1/runners:run_crt", {}, crt, true, true, std::move(done)});
}
void Client::sidPlay(const QByteArray& sid, int song, Callback done) {
  QList<QPair<QString, QString>> q;
  if (song > 0) q.append({"songnr", QString::number(song)});
  enqueue({"POST", "/v1/runners:sidplay", q, sid, true, true, std::move(done)});
}
void Client::mount(QChar drive, const QByteArray& image, const QString& type, const QString& mode, Callback done) {
  QList<QPair<QString, QString>> q;
  if (!type.isEmpty()) q.append({"type", type});
  if (!mode.isEmpty()) q.append({"mode", mode});
  enqueue({"POST", QString("/v1/drives/%1:mount").arg(drive.toLower()), q, image, true, true, std::move(done)});
}
void Client::removeDisk(QChar drive, Callback done) {
  enqueue({"PUT", QString("/v1/drives/%1:remove").arg(drive.toLower()), {}, {}, false, true, std::move(done)});
}
void Client::drives(Callback done) { enqueue({"GET", "/v1/drives", {}, {}, false, false, std::move(done)}); }
void Client::reset(Callback done) { enqueue({"PUT", "/v1/machine:reset", {}, {}, false, true, std::move(done)}); }
void Client::reboot(Callback done) { enqueue({"PUT", "/v1/machine:reboot", {}, {}, false, true, std::move(done)}); }
void Client::pause(Callback done) { enqueue({"PUT", "/v1/machine:pause", {}, {}, false, true, std::move(done)}); }
void Client::resume(Callback done) { enqueue({"PUT", "/v1/machine:resume", {}, {}, false, true, std::move(done)}); }

void Client::readMemory(quint16 address, int length, Callback done) {
  length = std::clamp(length, 1, 0x10000 - address);   // may not pass $FFFF
  enqueue({"GET",
           "/v1/machine:readmem",
           {{"address", hex4(address)}, {"length", QString::number(length)}},
           {},
           false,
           false,
           [done = std::move(done), length](const Reply& r) {
             Reply out = r;
             if (out.ok && out.body.size() != length) {
               out.ok = false;
               out.kind = ErrorKind::Http;
               out.error = tr("The Ultimate sent %1 bytes of memory instead of %2.").arg(r.body.size()).arg(length);
             }
             if (done) done(out);
           }});
}

void Client::writeMemory(quint16 address, const QByteArray& bytes, Callback done) {
  if (bytes.isEmpty() || address + bytes.size() > 0x10000) {
    Reply rep;
    rep.kind = ErrorKind::Http;
    rep.error = tr("Nothing to write, or the write passes $FFFF.");
    QTimer::singleShot(0, this, [done, rep] {
      if (done) done(rep);
    });
    return;
  }
  // PUT takes at most 128 bytes: the chunks go in order; the first failure ends it
  struct State {
    bool failed = false;
    int left = 0;
  };
  auto state = std::make_shared<State>();
  state->left = static_cast<int>((bytes.size() + 127) / 128);
  for (qsizetype at = 0; at < bytes.size(); at += 128) {
    const QByteArray part = bytes.mid(at, 128);
    const auto a = static_cast<quint16>(address + at);
    Request r{"PUT",
              "/v1/machine:writemem",
              {{"address", hex4(a)}, {"data", hexBytes(part)}},
              {},
              false,
              true,
              [state, done](const Reply& rep) {
                if (state->failed) return;
                if (!rep.ok) {
                  state->failed = true;
                  if (done) done(rep);
                  return;
                }
                if (--state->left == 0 && done) done(rep);
              }};
    r.spaced = at == 0;
    enqueue(std::move(r));
  }
}

void Client::typeText(const QString& text, Callback done) { typeChunk(toPetsciiKeys(text), std::move(done)); }

// Waits until the keyboard buffer is empty ($C6 = 0), then puts up to 10 keys in it.
void Client::typeChunk(QByteArray keys, Callback done) {
  if (keys.isEmpty()) {
    Reply rep;
    rep.ok = true;
    QTimer::singleShot(0, this, [done, rep] {
      if (done) done(rep);
    });
    return;
  }
  auto tries = std::make_shared<int>(0);
  auto poll = std::make_shared<std::function<void()>>();
  *poll = [this, keys, done, tries, poll] {
    readMemory(0x00c6, 1, [this, keys, done, tries, poll](const Reply& r) {
      if (!r.ok) {
        if (done) done(r);
        *poll = nullptr;
        return;
      }
      if (static_cast<unsigned char>(r.body.at(0)) != 0) {
        if (++*tries > 100) {   // about 5 s: the program doesn't read the keyboard
          Reply rep;
          rep.kind = ErrorKind::Timeout;
          rep.error = tr("The C64 didn't take the typed keys (its keyboard buffer stayed full).");
          if (done) done(rep);
          *poll = nullptr;
          return;
        }
        QTimer::singleShot(50, this, [poll] {
          if (*poll) (*poll)();
        });
        return;
      }
      const QByteArray now = keys.left(10);
      const QByteArray rest = keys.mid(10);
      writeMemory(0x0277, now, [this, now, rest, done, poll](const Reply& w) {
        if (!w.ok) {
          if (done) done(w);
          *poll = nullptr;
          return;
        }
        writeMemory(0x00c6, QByteArray(1, char(now.size())), [this, rest, done, poll](const Reply& c) {
          *poll = nullptr;
          if (!c.ok || rest.isEmpty()) {
            if (done) done(c);
            return;
          }
          typeChunk(rest, done);
        });
      });
    });
  };
  (*poll)();
}

}  // namespace ultimate
