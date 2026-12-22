// C64Wizard's name, version, credits and artwork (see Branding.hpp).

#include "Branding.hpp"

#include "ClickWatcher.hpp"

#include <QApplication>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QScreen>
#include <QTextDocument>
#include <QTranslator>
#include <QVBoxLayout>

#include <algorithm>

#ifndef C64W_VERSION
#define C64W_VERSION "0.0"
#endif

namespace branding {

QString appName() { return QStringLiteral("C64Wizard"); }
QString version() { return QStringLiteral(C64W_VERSION); }

QString creditsHtml() {
  return QObject::tr(
             "<p><b>C64Wizard</b> is based on <b>C64 Studio</b> by <b>Georg Rottensteiner</b> "
             "(<a href=\"https://github.com/GeorgRottensteiner/C64Studio\">github.com/GeorgRottensteiner/C64Studio</a>).<br>"
             "The design, file formats and original code are his. MIT License, "
             "Copyright &copy; 2011&ndash;2019 Georg Rottensteiner.</p>"
             "<p>New features by <b>Matias Lanzi</b> "
             "(<a href=\"%1\">@matiaslanzi</a>).</p>"
             "<p>No Commodore ROMs are included: the character ROMs are read from your VICE "
             "(&copy; Commodore Business Machines).</p>"
             "<p>Builds with Kick Assembler by Mads Nielsen and runs programs in VICE, the Versatile "
             "Commodore Emulator (neither is included).</p>")
      .arg(kAuthorUrl);
}

QString creditsPlain() {
  return QObject::tr(
      "Based on C64 Studio by Georg Rottensteiner (MIT License)\n"
      "New features by Matias Lanzi (@matiaslanzi)\n"
      "Character ROMs read from VICE (© Commodore Business Machines)\n"
      "Kick Assembler by Mads Nielsen · VICE");
}

QPixmap artwork(QSize size, qreal dpr) {
  QPixmap src(":/images/wizard.png");
  QPixmap out(size * dpr);
  out.setDevicePixelRatio(dpr);
  out.fill(Qt::black);
  if (src.isNull()) return out;
  // fill (cropping the longer side), smooth
  const QSize target = size * dpr;
  const QPixmap scaled = src.scaled(target, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
  // copy the device pixels 1:1 (no painter scaling)
  QPixmap crop = scaled.copy((scaled.width() - target.width()) / 2, (scaled.height() - target.height()) / 2, target.width(),
                             target.height());
  crop.setDevicePixelRatio(dpr);
  out = crop;
  return out;
}

QPixmap wizardFigure(int width, qreal dpr) {
  const QPixmap src(":/images/wizard.png");
  if (src.isNull()) return {};
  // the figurine on the desk, left of the keyboard (in the 1536x1024 picture)
  const QRect figure = QRect(170, 465, 200, 310).intersected(src.rect());
  QPixmap out = src.copy(figure).scaledToWidth(qRound(width * dpr), Qt::SmoothTransformation);
  out.setDevicePixelRatio(dpr);
  return out;
}

QPixmap splashPixmap(qreal dpr) {
  const QSize size(720, 480);   // the artwork is 3:2
  QPixmap pm = artwork(size, dpr);
  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing);
  p.setRenderHint(QPainter::TextAntialiasing);
  // a dark band at the bottom for the text
  const int band = 150;
  QLinearGradient g(0, size.height() - band - 40, 0, size.height());
  g.setColorAt(0, QColor(10, 6, 30, 0));
  g.setColorAt(0.25, QColor(10, 6, 30, 215));
  g.setColorAt(1, QColor(10, 6, 30, 240));
  p.fillRect(QRect(0, size.height() - band - 40, size.width(), band + 40), g);

  QFont title = p.font();
  title.setPixelSize(34);
  title.setBold(true);
  p.setFont(title);
  p.setPen(Qt::white);
  const int left = 24;
  int y = size.height() - band + 6;
  p.drawText(QRect(left, y, 400, 40), Qt::AlignLeft | Qt::AlignVCenter, appName());
  QFont small = p.font();
  small.setPixelSize(13);
  small.setBold(false);
  p.setFont(small);
  p.setPen(QColor(200, 190, 255));
  p.drawText(QRect(size.width() - 200 - left, y, 200, 40), Qt::AlignRight | Qt::AlignVCenter,
             QObject::tr("Version %1").arg(version()));
  y += 44;
  p.setPen(QColor(235, 235, 245));
  for (const QString& line : creditsPlain().split('\n')) {
    p.drawText(QRect(left, y, size.width() - 2 * left, 20), Qt::AlignLeft | Qt::AlignVCenter, line);
    y += 21;
  }
  p.setPen(QColor(255, 255, 255, 40));
  p.setBrush(Qt::NoBrush);
  p.drawRect(QRectF(0.5, 0.5, size.width() - 1, size.height() - 1));
  return pm;
}

std::function<void(const QUrl&)>& urlOpener() {
  static std::function<void(const QUrl&)> opener = [](const QUrl& u) { QDesktopServices::openUrl(u); };
  return opener;
}
void openUrl(const QUrl& url) { urlOpener()(url); }

Splash::Splash(QWidget* over) : QWidget(over, Qt::Window | Qt::FramelessWindowHint) {
  setObjectName("SplashScreen");
  setAttribute(Qt::WA_DeleteOnClose);
  setAttribute(Qt::WA_TranslucentBackground, false);
  const qreal dpr = std::max<qreal>(2.0, over ? over->devicePixelRatioF() : qApp->devicePixelRatio());
  m_pixmap = splashPixmap(dpr);
  setFixedSize(m_pixmap.deviceIndependentSize().toSize());
  setCursor(Qt::PointingHandCursor);
  setToolTip(tr("Click to close"));
  // centered over the main window (or the screen)
  const QRect area = over ? over->frameGeometry() : (screen() ? screen()->availableGeometry() : QRect(0, 0, 1280, 800));
  move(area.center() - rect().center());
  qApp->installEventFilter(this);
  // a click anywhere else on the Mac closes it too; queued, so it closes after AppKit's handler
  m_clicks = std::make_unique<ClickWatcher>([this] { QMetaObject::invokeMethod(this, &QWidget::close, Qt::QueuedConnection); });
}

Splash::~Splash() { qApp->removeEventFilter(this); }

bool Splash::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::MouseButtonPress && watched->isWidgetType()) {
    close();
  } else if (event->type() == QEvent::KeyPress && isVisible()) {
    const int key = static_cast<QKeyEvent*>(event)->key();
    if (key == Qt::Key_Escape || key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space) {
      close();
      return true;   // the key only closes the splash
    }
  }
  return QWidget::eventFilter(watched, event);
}

void Splash::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.drawPixmap(0, 0, m_pixmap);
}

AboutDialog::AboutDialog(QWidget* parent) : QDialog(parent) {
  setWindowTitle(tr("About %1").arg(appName()));
  auto* layout = new QVBoxLayout(this);
  auto* art = new QLabel;
  art->setObjectName("aboutArtwork");
  art->setPixmap(artwork(QSize(480, 320), devicePixelRatioF() > 0 ? devicePixelRatioF() : 2.0));
  art->setFixedSize(480, 320);
  layout->addWidget(art, 0, Qt::AlignHCenter);
  auto* title = new QLabel(QString("<h2>%1</h2>%2").arg(appName(), tr("Version %1").arg(version())));
  title->setObjectName("aboutTitle");
  layout->addWidget(title);
  auto* text = new QLabel(creditsHtml());
  text->setObjectName("aboutCredits");
  text->setWordWrap(true);
  text->setTextFormat(Qt::RichText);
  text->setTextInteractionFlags(Qt::TextBrowserInteraction);
  connect(text, &QLabel::linkActivated, this, [](const QString& link) { openUrl(QUrl(link)); });
  text->setFixedWidth(480);
  layout->addWidget(text);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  layout->addWidget(buttons);
}

}  // namespace branding

namespace {
// English plurals for messages written "%n file(s)" / "%n match(es)" (there is no translation
// file): "1 file", "2 files". Installed when the application object is created.
class EnglishPlurals : public QTranslator {
public:
  using QTranslator::QTranslator;
  bool isEmpty() const override { return false; }
  QString translate(const char*, const char* source, const char*, int n) const override {
    if (n < 0 || !source) return {};
    QString s = QString::fromUtf8(source);
    if (!s.contains("(s)") && !s.contains("(es)")) return {};
    s.replace("(es)", n == 1 ? "" : "es");
    s.replace("(s)", n == 1 ? "" : "s");
    if (n != 1) s.replace(" is ", " are ");
    return s;
  }
};

void installEnglishPlurals() {
  static EnglishPlurals* t = nullptr;
  if (t) return;
  t = new EnglishPlurals(QCoreApplication::instance());
  QCoreApplication::installTranslator(t);
}
}  // namespace
Q_COREAPP_STARTUP_FUNCTION(installEnglishPlurals)
