#pragma once
// Client for the REST API ("web remote") of the Ultimate 64, Commodore 64 Ultimate and
// 1541 Ultimate-II(+) firmware, 3.11 and newer. Qt Core and Network only (the c64w-build CLI uses
// it too).
//
// Checked against https://1541u-documentation.readthedocs.io/en/latest/api/api_calls.html
// (read 2026-12-13):
// - The REST API exists from firmware 3.11; the network password (X-Password header) from 3.12.
//   A wrong or missing password answers 403 and does nothing.
// - POST /v1/runners:run_prg | :load_prg | :run_crt | :sidplay take the file "attached". The page
//   does not say how; this client sends it as the raw request body (application/octet-stream).
// - POST /v1/drives/<drive>:mount?type=d64|g64|d71|g71|d81&mode=readwrite|readonly|unlinked takes
//   the image the same way. The page doesn't say whether mounting resets or autostarts (it
//   doesn't: Run does that itself, see MainWindow).
// - PUT /v1/machine:reset | :reboot | :pause | :resume. GET /v1/machine:readmem?address=<hex>
//   &length=<1..65536, default 256> answers binary. PUT /v1/machine:writemem?address=<hex>&data=
//   <hex bytes> takes at most 128 bytes (longer writes are sent as several). Through DMA, with
//   the current memory map; the 6510's own port ($00/$01) can't be written.
// - GET /v1/version {"version":"0.1","errors":[]}; GET /v1/info {"product","firmware_version",
//   "fpga_version","core_version" (U64),"hostname","unique_id",...,"errors"}. No minimum firmware
//   is stated for /v1/info, pause/resume or readmem/writemem: 404 is reported as "not supported".
// - Errors come as {"errors":[...]} with the status code (400, 403, 404, 501 on hardware without
//   the U64's input hardware).
//
// Requests go out one at a time, in order (the Ultimate's web server is small); writes can be
// spaced by a minimum interval (the rate limit in Preferences > Ultimate). Nothing here writes
// the Ultimate's configuration or flash: there is no call for /v1/configs or the files routes.

#include <QByteArray>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QQueue>
#include <QString>
#include <QUrl>

#include <functional>
#include <optional>

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

namespace ultimate {

enum class ErrorKind {
  None,
  Unreachable,    // no connection (host not found, refused, network down)
  Forbidden,      // 403: wrong or missing network password
  NotSupported,   // 404 / 501: the firmware or the hardware doesn't have this call
  Timeout,        // no answer in time
  Http,           // another HTTP error, or "errors" in the answer
  NotConfigured,  // no host set
};

struct Reply {
  bool ok = false;
  ErrorKind kind = ErrorKind::None;
  int status = 0;        // HTTP status, 0 without an answer
  QString error;         // for people: what went wrong and what to do
  QByteArray body;       // the answer (binary for readmem)
  QJsonObject json;      // the answer as JSON, when it is JSON
  qint64 elapsedMs = 0;
  qint64 bytesSent = 0;
};
using Callback = std::function<void(const Reply&)>;

// The firmware's information, from /v1/info (and /v1/version).
struct DeviceInfo {
  QString product;           // "Ultimate 64", "C64 Ultimate", "Ultimate-II+" ...
  QString firmware;          // "3.12"
  QString fpga;
  QString core;
  QString hostname;
  QString apiVersion;        // /v1/version's "version"
  QString displayName() const;   // "Ultimate 64 (firmware 3.12)"
};
DeviceInfo parseInfo(const QJsonObject& info, const QJsonObject& version = {});

// "192.168.1.64", "u64.local:8080", "http://10.0.0.2/" -> "http://192.168.1.64" (no trailing
// slash; https kept). Empty for empty input.
QString normalizeHost(const QString& input);
// Disk image type for a file: "d64", "g64", "d71", "g71", "d81"; empty if it isn't one.
QString diskImageType(const QString& path);
// The C64 keyboard buffer (KERNAL $0277, count in $C6) takes PETSCII: ASCII letters become
// the unshifted letters (what a C64 shows as upper case), \n becomes RETURN ($0D).
QByteArray toPetsciiKeys(const QString& text);
// Hex string for writemem's data parameter ("0504").
QString hexBytes(const QByteArray& bytes);

class Client : public QObject {
  Q_OBJECT
public:
  explicit Client(QObject* parent = nullptr);
  ~Client() override;

  void setHost(const QString& host);   // normalized with normalizeHost
  QString host() const { return m_host; }
  void setPassword(const QString& password) { m_password = password; }
  bool hasPassword() const { return !m_password.isEmpty(); }
  void setTimeoutMs(int ms) { m_timeoutMs = ms; }
  int timeoutMs() const { return m_timeoutMs; }
  // Upload timeout: big images take longer (the timeout grows by 1 s per 64 KB).
  void setMinWriteIntervalMs(int ms) { m_minWriteIntervalMs = ms; }
  int minWriteIntervalMs() const { return m_minWriteIntervalMs; }
  QUrl url(const QString& path, const QList<QPair<QString, QString>>& query = {}) const;

  // ---- calls (each answers once, on the client's thread)
  void version(Callback done);
  void info(Callback done);
  // version + info: the device's name and firmware (done gets the DeviceInfo when it worked)
  void identify(std::function<void(const Reply&, const DeviceInfo&)> done);
  void runPrg(const QByteArray& prg, Callback done);
  void loadPrg(const QByteArray& prg, Callback done);
  void runCrt(const QByteArray& crt, Callback done);
  void sidPlay(const QByteArray& sid, int song, Callback done);   // song < 1: the default song
  // type: "d64" ...; mode: "readwrite", "readonly" or "unlinked" (empty: the firmware's default)
  void mount(QChar drive, const QByteArray& image, const QString& type, const QString& mode, Callback done);
  void removeDisk(QChar drive, Callback done);
  void drives(Callback done);
  void reset(Callback done);
  void reboot(Callback done);
  void pause(Callback done);
  void resume(Callback done);
  void readMemory(quint16 address, int length, Callback done);
  // Several PUT writemem calls of at most 128 bytes; done once with the last (or first failed).
  void writeMemory(quint16 address, const QByteArray& bytes, Callback done);
  // Types into the KERNAL keyboard buffer (10 keys at a time, waiting until the C64 took them).
  void typeText(const QString& text, Callback done);

  int pending() const { return static_cast<int>(m_queue.size()) + (m_current ? 1 : 0); }
  // Drops what hasn't been sent yet (their callbacks get a "cancelled" error).
  void cancelPending();

  // For people: the message for a failed call (also in Reply::error).
  static QString describe(ErrorKind kind, int status, const QString& host, const QString& path, const QString& detail);

signals:
  void busyChanged(bool busy);
  // every answer (for the status of the connection): ok, and the error when not
  void replied(bool ok, const QString& error);

private:
  struct Request {
    QByteArray method;   // GET PUT POST
    QString path;
    QList<QPair<QString, QString>> query;
    QByteArray body;
    bool hasBody = false;
    bool isWrite = false;
    Callback done;
    bool spaced = true;   // the rate limit applies (not to the later chunks of one write)
  };
  void enqueue(Request r);
  void pump();
  void finish(const Reply& r);
  void typeChunk(QByteArray keys, Callback done);

  QNetworkAccessManager* m_net = nullptr;
  QString m_host;
  QString m_password;
  int m_timeoutMs = 5000;
  int m_minWriteIntervalMs = 0;
  QQueue<Request> m_queue;
  std::optional<Request> m_currentRequest;
  QPointer<QNetworkReply> m_current;
  QTimer* m_timeout = nullptr;
  QTimer* m_spacing = nullptr;
  QElapsedTimer m_clock;
  QElapsedTimer m_lastWrite;
  bool m_timedOut = false;
};

}  // namespace ultimate
