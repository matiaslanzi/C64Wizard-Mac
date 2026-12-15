#pragma once
// C64Wizard's name, version, credits and artwork (the splash screen and Help > About).

#include <QDialog>
#include <QPixmap>
#include <QString>
#include <QUrl>
#include <QWidget>

#include <functional>
#include <memory>

class ClickWatcher;

namespace branding {

QString appName();      // "C64Wizard"
QString version();      // from CMake's project version

// The credits as rich text: based on C64 Studio by Georg Rottensteiner (MIT), new features by
// Matias Lanzi, the C64 character ROM by Commodore, Kick Assembler and VICE as external tools.
QString creditsHtml();
QString creditsPlain();  // the same, one line per credit

// The wizard artwork, scaled to fill `size` (logical pixels), drawn at devicePixelRatio.
QPixmap artwork(QSize size, qreal devicePixelRatio);
// The little wizard figure from the artwork (for the setup wizard's side), `width` points wide.
QPixmap wizardFigure(int width, qreal devicePixelRatio);
// The splash: the artwork with the name, the version and the credits on a dark band (it is
// its own picture, so it looks the same in light and dark mode).
QPixmap splashPixmap(qreal devicePixelRatio);

// Opens a web page in the user's browser (QDesktopServices). Tests replace the opener.
void openUrl(const QUrl& url);
std::function<void(const QUrl&)>& urlOpener();

inline const char* kAuthorUrl = "https://matiaslanzi.com";
inline const char* kCommodoreNavigatorUrl = "https://commodorenavigator.com/";

// The splash: stays until a click anywhere (in the app, another app or the desktop) or
// Esc / Return / Space. It floats over the main window only.
class Splash : public QWidget {
  Q_OBJECT
public:
  explicit Splash(QWidget* over = nullptr);
  ~Splash() override;

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;
  void paintEvent(QPaintEvent*) override;

private:
  QPixmap m_pixmap;
  std::unique_ptr<ClickWatcher> m_clicks;   // clicks outside Qt's widgets
};

// Help > About: the artwork and the credits.
class AboutDialog : public QDialog {
  Q_OBJECT
public:
  explicit AboutDialog(QWidget* parent = nullptr);
};

}  // namespace branding
