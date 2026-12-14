// C64Wizard's entry point: the application, the splash screen and the main window.

#include "Branding.hpp"
#include "MainWindow.hpp"
#include "ThemeManager.hpp"
#include "SetupWizard.hpp"

#include <QApplication>
#include <QSettings>
#include <QTimer>

int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  QApplication::setApplicationName("C64Wizard");
  QApplication::setOrganizationName("C64Wizard");
  QApplication::setApplicationDisplayName("C64Wizard");

  // C64W_SETTINGS_NAME: separate, fresh preferences (for test copies of the app)
  const QString settingsName = qEnvironmentVariable("C64W_SETTINGS_NAME");
  if (!settingsName.isEmpty()) QApplication::setApplicationName(settingsName);

  QStringList files;
  bool splash = QSettings().value("ui/showSplash", true).toBool();
  for (const QString& a : app.arguments().mid(1)) {
    if (a == "--no-splash") splash = false;
    else if (!a.startsWith("-")) files << a;
  }

  ThemeManager::instance().apply();   // appearance, color scheme and editor font from the settings
  MainWindow w;
  w.show();
  // each project named on the command line opens in a window of its own
  for (const QString& f : files) w.openProjectWindow(f);

  // the first-run setup, once the splash is closed (or right away without one)
  auto runSetup = [&w] {
    if (setup::needed()) w.runSetupWizard();
  };
  if (splash) {
    // stays until a click or Esc / Return / Space
    auto* screen = new branding::Splash(&w);
    QObject::connect(screen, &QObject::destroyed, &w, [runSetup] { QTimer::singleShot(0, runSetup); });
    screen->show();
    screen->raise();
  } else {
    QTimer::singleShot(0, runSetup);
  }
  return app.exec();
}
