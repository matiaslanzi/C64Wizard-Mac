// C64Wizard's entry point: the application, the splash screen and the main window.

#include "AppSettings.hpp"
#include "Branding.hpp"
#include "MainWindow.hpp"
#include "SetupWizard.hpp"
#include "ThemeManager.hpp"

#include <QApplication>
#include <QTimer>

int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  QApplication::setApplicationName(branding::appName());
  QApplication::setOrganizationName(branding::appName());
  QApplication::setApplicationDisplayName(branding::appName());

  // C64W_SETTINGS_NAME: separate, fresh preferences (for test copies of the app)
  const QString settingsName = qEnvironmentVariable("C64W_SETTINGS_NAME");
  if (!settingsName.isEmpty()) QApplication::setApplicationName(settingsName);

  QStringList files;
  bool splash = settings::showSplash();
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
