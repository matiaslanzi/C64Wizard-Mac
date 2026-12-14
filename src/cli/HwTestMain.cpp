// c64w-build --hwtest: runs a hardware test file (*.hwtest.json) on the Ultimate or in VICE,
// prints each test's result and writes JUnit XML. Exit status 0 when every test passed, 1 when
// one failed, 2 when the tests couldn't run.
//
//   c64w-build --hwtest tests.hwtest.json [--target ultimate|vice] [--host 192.168.1.64]
//              [--vice /path/to/x64sc] [--junit out.xml] [--no-warp]
//
// The Ultimate's address and VICE's location default to C64Wizard's own settings. The network
// password is read from C64W_ULTIMATE_PASSWORD, else from where C64Wizard keeps it (the
// Keychain).

#include "HardwareTestRunner.hpp"
#include "UltimateClient.hpp"
#include "UltimateSettings.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTextStream>
#include <QTimer>

#include <iostream>

int runHardwareTests(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName(qEnvironmentVariable("C64W_SETTINGS_NAME", "C64Wizard"));
  QString file, target = "ultimate", host, vice, junit;
  bool warp = true;
  const QStringList args = app.arguments();
  for (qsizetype i = 1; i < args.size(); ++i) {
    const QString a = args[i];
    auto next = [&]() { return i + 1 < args.size() ? args[++i] : QString(); };
    if (a == "--hwtest") file = next();
    else if (a == "--target") target = next().toLower();
    else if (a == "--host") host = next();
    else if (a == "--vice") vice = next();
    else if (a == "--junit") junit = next();
    else if (a == "--no-warp") warp = false;
    else {
      std::cerr << "unknown argument: " << a.toStdString() << "\n";
      return 2;
    }
  }
  if (file.isEmpty() || (target != "ultimate" && target != "vice")) {
    std::cerr << "usage: c64w-build --hwtest tests.hwtest.json [--target ultimate|vice] [--host H] [--vice x64sc] "
                 "[--junit out.xml] [--no-warp]\n";
    return 2;
  }
  std::string error;
  const auto suite = c64::hwtest::loadSuite(QFileInfo(file).absoluteFilePath().toStdString(), &error);
  if (!suite) {
    std::cerr << file.toStdString() << ": " << error << "\n";
    return 2;
  }
  ultimate::Client client;
  hwtest::Target* t = nullptr;
  if (target == "ultimate") {
    auto s = ultimate::Settings::load();
    if (!host.isEmpty()) s.host = ultimate::normalizeHost(host);
    if (!s.configured()) {
      std::cerr << "no Ultimate: pass --host or set it in C64Wizard's Preferences > Ultimate\n";
      return 2;
    }
    s.apply(client);
    if (qEnvironmentVariableIsSet("C64W_ULTIMATE_PASSWORD")) client.setPassword(qEnvironmentVariable("C64W_ULTIMATE_PASSWORD"));
    auto* u = new hwtest::UltimateTarget(&client, &app);
    u->drive = s.drive;
    t = u;
  } else {
    if (vice.isEmpty()) vice = QSettings().value("tools/vice").toString();
    if (vice.isEmpty() || !QFileInfo::exists(vice)) {
      std::cerr << "VICE not found: pass --vice /path/to/x64sc\n";
      return 2;
    }
    auto* v = new hwtest::ViceTarget(vice, {}, &app);
    v->warp = warp;
    t = v;
  }
  hwtest::Runner runner;
  QObject::connect(&runner, &hwtest::Runner::log, [](const QString& line) { std::cout << line.toStdString() << std::endl; });
  int status = 2;
  QObject::connect(&runner, &hwtest::Runner::finished, [&](int passed, int failed) {
    if (junit.isEmpty()) {
      const QFileInfo f(file);
      QString base = f.fileName();
      base.remove(".hwtest.json").remove(".json");
      junit = QDir(f.absolutePath()).filePath("build/" + base + "-junit.xml");
    }
    QDir().mkpath(QFileInfo(junit).absolutePath());
    QFile out(junit);
    if (out.open(QIODevice::WriteOnly | QIODevice::Truncate))
      out.write(
          QByteArray::fromStdString(c64::hwtest::junitXml(*suite, runner.results(), t->name().toStdString(),
                                                          QDateTime::currentDateTime().toString(Qt::ISODate).toStdString())));
    std::cout << "JUnit XML: " << junit.toStdString() << "\n";
    status = failed == 0 && passed > 0 ? 0 : 1;
    QTimer::singleShot(0, &app, &QCoreApplication::quit);
  });
  runner.start(*suite, t);
  app.exec();
  return status;
}
