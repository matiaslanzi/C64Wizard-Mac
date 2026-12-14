// The Ultimate's REST client against a fake Ultimate (FakeUltimate.hpp): methods, paths,
// headers, bodies, the password, error kinds and timeouts, chunked writes, typing and the
// rate limit.
#include "FakeUltimate.hpp"
#include "UltimateClient.hpp"
#include "UltimateSettings.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QSettings>
#include <QTest>

using namespace ultimate;

namespace {

// Runs a call and waits for its answer.
Reply wait(const std::function<void(Callback)>& call, int ms = 5000) {
  bool done = false;
  Reply out;
  call([&](const Reply& r) {
    out = r;
    done = true;
  });
  QElapsedTimer t;
  t.start();
  while (!done && t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
  if (!done) out.error = "test: no answer";
  return out;
}

QByteArray prg(quint16 load, const QByteArray& data) {
  QByteArray b;
  b += char(load & 0xff);
  b += char(load >> 8);
  return b + data;
}

}  // namespace

class UltimateClientTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase() {
    QCoreApplication::setOrganizationName("C64WizardTests");
    QCoreApplication::setApplicationName("ultimate_tests");
    qputenv("C64W_ULTIMATE_PASSWORD_STORE", "settings");
    QSettings().clear();
  }

  void helpers() {
    QCOMPARE(normalizeHost("192.168.1.64"), QString("http://192.168.1.64"));
    QCOMPARE(normalizeHost(" u64.local:8080/ "), QString("http://u64.local:8080"));
    QCOMPARE(normalizeHost("https://x/"), QString("https://x"));
    QCOMPARE(normalizeHost(""), QString());
    QCOMPARE(diskImageType("/a/b/Game.D64"), QString("d64"));
    QCOMPARE(diskImageType("x.g71"), QString("g71"));
    QCOMPARE(diskImageType("x.prg"), QString());
    QCOMPARE(toPetsciiKeys("run\n"), QByteArray("RUN\r"));
    QCOMPARE(toPetsciiKeys("LOAD\"*\",8"), QByteArray("LOAD\"*\",8"));
    QCOMPARE(hexBytes(QByteArray::fromHex("0504ff")), QString("0504FF"));
    const DeviceInfo d =
        parseInfo(QJsonObject{{"product", "C64 Ultimate"}, {"firmware_version", "3.14"}, {"hostname", "Kitchen"}});
    QCOMPARE(d.displayName(), QString("C64 Ultimate \"Kitchen\" (firmware 3.14)"));
  }

  void identify() {
    FakeUltimate fake;
    Client c;
    c.setHost(fake.host());
    bool done = false;
    DeviceInfo info;
    Reply rep;
    c.identify([&](const Reply& r, const DeviceInfo& i) {
      rep = r;
      info = i;
      done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY2(rep.ok, qPrintable(rep.error));
    QCOMPARE(info.product, QString("Ultimate 64"));
    QCOMPARE(info.firmware, QString("3.12"));
    QCOMPARE(info.apiVersion, QString("0.1"));
    QCOMPARE(fake.requests.size(), 2);
    QCOMPARE(fake.requests[0].method, QByteArray("GET"));
    QCOMPARE(fake.requests[0].path, QString("/v1/version"));
    QCOMPARE(fake.requests[1].path, QString("/v1/info"));
    QVERIFY(!fake.requests[0].headers.contains("x-password"));   // none set: none sent
  }

  void identifyWithoutInfo() {   // firmware without /v1/info: the version still identifies it
    FakeUltimate fake;
    fake.statusFor["/v1/info"] = 404;
    Client c;
    c.setHost(fake.host());
    bool done = false;
    DeviceInfo info;
    Reply rep;
    c.identify([&](const Reply& r, const DeviceInfo& i) {
      rep = r;
      info = i;
      done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY(rep.ok);
    QCOMPARE(info.displayName(), QString("Ultimate (REST API 0.1)"));
  }

  void runnersSendTheFileAsTheBody() {
    FakeUltimate fake;
    Client c;
    c.setHost(fake.host());
    const QByteArray program = prg(0x0801, QByteArray::fromHex("0b080a009e32303631000000a9008d20d060"));
    Reply r = wait([&](Callback cb) { c.runPrg(program, cb); });
    QVERIFY2(r.ok, qPrintable(r.error));
    const auto* req = fake.last("/v1/runners:run_prg");
    QVERIFY(req);
    QCOMPARE(req->method, QByteArray("POST"));
    QCOMPARE(req->body, program);
    QCOMPARE(req->headers.value("content-type"), QByteArray("application/octet-stream"));
    QCOMPARE(fake.memory.mid(0x0801, program.size() - 2), program.mid(2));
    QCOMPARE(r.bytesSent, qint64(program.size()));

    QVERIFY(wait([&](Callback cb) { c.loadPrg(program, cb); }).ok);
    QCOMPARE(fake.last("/v1/runners:load_prg")->body, program);
    const QByteArray crt = QByteArray("C64 CARTRIDGE   ") + QByteArray(48, '\1');
    QVERIFY(wait([&](Callback cb) { c.runCrt(crt, cb); }).ok);
    QCOMPARE(fake.last("/v1/runners:run_crt")->body, crt);
    QCOMPARE(fake.last("/v1/runners:run_crt")->method, QByteArray("POST"));
    QVERIFY(wait([&](Callback cb) { c.sidPlay("PSID", 3, cb); }).ok);
    QCOMPARE(fake.last("/v1/runners:sidplay")->query.queryItemValue("songnr"), QString("3"));
    QVERIFY(wait([&](Callback cb) { c.sidPlay("PSID", 0, cb); }).ok);
    QVERIFY(!fake.last("/v1/runners:sidplay")->query.hasQueryItem("songnr"));
  }

  void mountAndMachine() {
    FakeUltimate fake;
    Client c;
    c.setHost(fake.host());
    const QByteArray image(174848, '\x42');
    QVERIFY(wait([&](Callback cb) { c.mount('A', image, "d64", "unlinked", cb); }).ok);
    const auto* m = fake.last("/v1/drives/a:mount");
    QVERIFY(m);
    QCOMPARE(m->method, QByteArray("POST"));
    QCOMPARE(m->query.queryItemValue("type"), QString("d64"));
    QCOMPARE(m->query.queryItemValue("mode"), QString("unlinked"));
    QCOMPARE(m->body.size(), image.size());
    QVERIFY(m->body == image);
    QVERIFY(wait([&](Callback cb) { c.removeDisk('b', cb); }).ok);
    QCOMPARE(fake.last("/v1/drives/b:remove")->method, QByteArray("PUT"));
    QVERIFY(wait([&](Callback cb) { c.drives(cb); }).ok);
    QCOMPARE(fake.last("/v1/drives")->method, QByteArray("GET"));
    for (const auto& [call, path] : std::vector<std::pair<std::function<void(Callback)>, QString>>{
             {[&](Callback cb) { c.reset(cb); }, "/v1/machine:reset"},
             {[&](Callback cb) { c.reboot(cb); }, "/v1/machine:reboot"},
             {[&](Callback cb) { c.pause(cb); }, "/v1/machine:pause"},
             {[&](Callback cb) { c.resume(cb); }, "/v1/machine:resume"}}) {
      QVERIFY(wait(call).ok);
      QVERIFY2(fake.last(path), qPrintable(path));
      QCOMPARE(fake.last(path)->method, QByteArray("PUT"));
      QVERIFY(fake.last(path)->body.isEmpty());
    }
  }

  void password() {
    FakeUltimate fake;
    fake.password = "s3cret";
    Client c;
    c.setHost(fake.host());
    Reply r = wait([&](Callback cb) { c.version(cb); });
    QVERIFY(!r.ok);
    QCOMPARE(r.kind, ErrorKind::Forbidden);
    QCOMPARE(r.status, 403);
    QVERIFY2(r.error.contains("password") && r.error.contains("Preferences > Ultimate"), qPrintable(r.error));
    c.setPassword("wrong");
    QCOMPARE(wait([&](Callback cb) { c.version(cb); }).kind, ErrorKind::Forbidden);
    c.setPassword("s3cret");
    r = wait([&](Callback cb) { c.version(cb); });
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(fake.requests.last().headers.value("x-password"), QByteArray("s3cret"));
  }

  void passwordStoredInSettingsForTests() {
    QCOMPARE(passwordStore(), PasswordStore::Settings);
    QVERIFY(setPassword("10.0.0.5", "pw1"));
    QCOMPARE(ultimate::password("http://10.0.0.5/"), QString("pw1"));
    QVERIFY(setPassword("10.0.0.5", ""));
    QCOMPARE(ultimate::password("10.0.0.5"), QString());
    Settings s;
    s.host = "10.0.0.6";
    s.writesPerSecond = 10;
    s.save();
    setPassword("10.0.0.6", "pw2");
    Client c;
    Settings::load().apply(c);
    QCOMPARE(c.host(), QString("http://10.0.0.6"));
    QVERIFY(c.hasPassword());
    QCOMPARE(c.minWriteIntervalMs(), 100);
    QSettings().clear();
  }

  void errorKinds() {
    FakeUltimate fake;
    Client c;
    c.setHost(fake.host());
    fake.statusFor["/v1/runners:run_crt"] = 404;
    Reply r = wait([&](Callback cb) { c.runCrt("x", cb); });
    QCOMPARE(r.kind, ErrorKind::NotSupported);
    QVERIFY2(r.error.contains("firmware 3.11"), qPrintable(r.error));
    fake.statusFor["/v1/runners:run_crt"] = 501;
    QCOMPARE(wait([&](Callback cb) { c.runCrt("x", cb); }).kind, ErrorKind::NotSupported);
    fake.statusFor["/v1/runners:run_crt"] = 400;
    r = wait([&](Callback cb) { c.runCrt("x", cb); });
    QCOMPARE(r.kind, ErrorKind::Http);
    QVERIFY2(r.error.contains("400") && r.error.contains("fake error"), qPrintable(r.error));

    Client none;
    r = wait([&](Callback cb) { none.reset(cb); });
    QCOMPARE(r.kind, ErrorKind::NotConfigured);
    QVERIFY(r.error.contains("Preferences > Ultimate"));
  }

  void unreachable() {
    quint16 port = 0;
    {
      QTcpServer s;
      s.listen(QHostAddress::LocalHost, 0);
      port = s.serverPort();
    }   // closed again: nothing listens there
    Client c;
    c.setHost(QString("127.0.0.1:%1").arg(port));
    const Reply r = wait([&](Callback cb) { c.version(cb); });
    QCOMPARE(r.kind, ErrorKind::Unreachable);
    QVERIFY2(r.error.contains("Can't reach the Ultimate"), qPrintable(r.error));
  }

  void timeout() {
    FakeUltimate fake;
    fake.silent.insert("/v1/machine:reset");
    Client c;
    c.setHost(fake.host());
    c.setTimeoutMs(300);
    QElapsedTimer t;
    t.start();
    const Reply r = wait([&](Callback cb) { c.reset(cb); });
    QCOMPARE(r.kind, ErrorKind::Timeout);
    QVERIFY2(r.error.contains("didn't answer"), qPrintable(r.error));
    QVERIFY(t.elapsed() >= 250 && t.elapsed() < 3000);
    // the next call still works
    QVERIFY(wait([&](Callback cb) { c.version(cb); }).ok);
  }

  void memoryReadAndChunkedWrites() {
    FakeUltimate fake;
    Client c;
    c.setHost(fake.host());
    QByteArray data;
    for (int i = 0; i < 300; ++i) data += char(i * 7);
    Reply r = wait([&](Callback cb) { c.writeMemory(0xc000, data, cb); });
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(fake.count("/v1/machine:writemem"), 3);   // 128 + 128 + 44
    QCOMPARE(fake.requests[0].method, QByteArray("PUT"));
    QCOMPARE(fake.requests[0].query.queryItemValue("address"), QString("C000"));
    QCOMPARE(fake.requests[1].query.queryItemValue("address"), QString("C080"));
    QCOMPARE(fake.requests[2].query.queryItemValue("address"), QString("C100"));
    QCOMPARE(fake.requests[2].query.queryItemValue("data").size(), 88);
    QCOMPARE(fake.memory.mid(0xc000, 300), data);
    r = wait([&](Callback cb) { c.readMemory(0xc000, 300, cb); });
    QVERIFY(r.ok);
    QCOMPARE(r.body, data);
    QCOMPARE(fake.last("/v1/machine:readmem")->query.queryItemValue("length"), QString("300"));
    r = wait([&](Callback cb) { c.readMemory(0xfff0, 100, cb); });   // not past $FFFF
    QVERIFY(r.ok);
    QCOMPARE(r.body.size(), 16);
    QVERIFY(!wait([&](Callback cb) { c.writeMemory(0xfff0, QByteArray(32, 1), cb); }).ok);
  }

  void typing() {
    FakeUltimate fake;
    Client c;
    c.setHost(fake.host());
    QList<QByteArray> typed;
    fake.onRequest = [&](const FakeUltimate::Request& r) {
      if (r.path == "/v1/machine:writemem" && r.query.queryItemValue("address") == "0277")
        typed << QByteArray::fromHex(r.query.queryItemValue("data").toLatin1());
    };
    const Reply r = wait([&](Callback cb) { c.typeText("load\"*\",8,1\nrun\n", cb); });
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(typed.size(), 2);   // 10 keys at a time
    QCOMPARE(typed[0], QByteArray("LOAD\"*\",8,"));
    QCOMPARE(typed[1], QByteArray("1\rRUN\r"));
    // a full buffer the program never reads: an error, not a hang
    fake.keyboardEatsKeys = false;
    fake.memory[0xc6] = 3;
    const Reply stuck = wait([&](Callback cb) { c.typeText("x", cb); }, 15000);
    QVERIFY(!stuck.ok);
    QVERIFY(stuck.error.contains("keyboard buffer"));
  }

  void rateLimitAndOrder() {
    FakeUltimate fake;
    Client c;
    c.setHost(fake.host());
    c.setMinWriteIntervalMs(100);
    QList<int> order;
    QElapsedTimer t;
    t.start();
    for (int i = 0; i < 4; ++i)
      c.writeMemory(static_cast<quint16>(0x2000 + i), QByteArray(1, char(i)), [&order, i](const Reply&) { order << i; });
    c.version([&order](const Reply&) { order << 99; });   // reads aren't spaced, but stay in order
    QTRY_COMPARE(order.size(), 5);
    QCOMPARE(order, (QList<int>{0, 1, 2, 3, 99}));
    QVERIFY2(t.elapsed() >= 280, qPrintable(QString::number(t.elapsed())));
    QCOMPARE(c.pending(), 0);
  }

  void answeredErrorsArrayIsAnError() {
    FakeUltimate fake;
    fake.info["errors"] = QJsonArray{"drive not present"};
    Client c;
    c.setHost(fake.host());
    const Reply r = wait([&](Callback cb) { c.info(cb); });
    QVERIFY(!r.ok);
    QVERIFY(r.error.contains("drive not present"));
  }
};

QTEST_GUILESS_MAIN(UltimateClientTests)
#include "test_ultimate.moc"
