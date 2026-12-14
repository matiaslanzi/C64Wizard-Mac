#pragma once
// Remote control of Retro Debugger / C64 65XE NES Debugger through its WebSocket server
// (ws://127.0.0.1:3563/stream; Settings > WebSockets debugger server, or
// RunDebuggerServerWebSockets in ~/Library/RetroDebugger/settings.hjson).
// A request is JSON {"fn":"c64/pause","token":"7","params":{}} (binary data after a NUL);
// the answer carries the same token, a status (200) and a result, or binary data after a NUL.
// Events ("breakpoint", "emulation.paused", "emulation.continued") come to subscribers.
// Checked against RetroDebugger's src/Remote (CDebuggerServerWebSockets.cpp,
// CDebuggerServerApi.cpp) and against a running build. The WebSocket framing is done here over
// QTcpSocket, so the app needs no Qt WebSockets module.

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <functional>

class QTcpSocket;
class QTimer;

class RetroDebuggerLink : public QObject {
  Q_OBJECT
public:
  explicit RetroDebuggerLink(QObject* parent = nullptr);
  ~RetroDebuggerLink() override;

  // Tries to connect until it works, keepTrying() turns false or the time is up.
  void connectTo(quint16 port, int timeoutMs, std::function<bool()> keepTrying = {});
  bool isConnected() const { return m_connected; }
  void close();

  using Reply = std::function<void(int status, const QJsonObject& result, const QByteArray& binary)>;
  // fn without the platform: "pause", "cpu/status" (sent as "c64/pause" ...); "server/..." as is.
  void call(const QString& fn, const QJsonObject& params = {}, Reply done = {}, const QByteArray& binary = {});

  // Where to find the server: the port in Retro Debugger's settings (3563 if not set), and
  // whether the server is turned on there.
  struct Settings {
    QString file;   // settings.hjson, empty if there is none yet
    bool serverOn = false;
    quint16 port = 3563;
  };
  static Settings readSettings(const QString& folder = QString());   // default ~/Library/RetroDebugger
  // Turns the server on in settings.hjson (keeping settings.hjson.before-c64wizard the first
  // time); false if there is no settings file yet. Read once, when Retro Debugger starts.
  static bool turnServerOn(const QString& folder = QString(), QString* note = nullptr);

signals:
  void connected();
  void connectFailed();
  void disconnected();
  void eventReceived(const QString& name, const QJsonObject& data);

public:
  // WebSocket framing (RFC 6455), client side: a masked frame, and parsing the server's frames.
  static QByteArray encodeFrame(int opcode, const QByteArray& payload, quint32 mask);
  struct Frame {
    bool fin = true;
    int opcode = 0;
    QByteArray payload;
  };
  // Takes one whole frame off the front of buf; false if it isn't all there yet.
  static bool decodeFrame(QByteArray& buf, Frame& out);

private:
  void tryOpen();
  void onReadyRead();
  void onMessage(const QByteArray& message);
  void sendFrame(int opcode, const QByteArray& payload);
  QTcpSocket* m_socket = nullptr;
  QByteArray m_in;               // bytes not parsed yet
  QByteArray m_message;          // a message in fragments
  bool m_upgraded = false;       // the HTTP handshake is done
  QTimer* m_retry = nullptr;
  quint16 m_port = 3563;
  qint64 m_deadline = 0;
  std::function<bool()> m_keepTrying;
  bool m_connected = false;
  int m_next = 1;
  QHash<QString, Reply> m_pending;
};
