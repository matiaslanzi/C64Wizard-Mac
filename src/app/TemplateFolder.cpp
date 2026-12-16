// The folder of the user's templates for new sources (see TemplateFolder.hpp).

#include "TemplateFolder.hpp"

#include "Branding.hpp"

#include <QDir>
#include <QStandardPaths>
#include <QUrl>

namespace templatefolder {

QString path() {
  const QString env = qEnvironmentVariable("C64W_TEMPLATES_DIR");
  if (!env.isEmpty()) return env;
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("Templates");
}

std::string source(c64::templates::Kind kind, c64::MachineType machine, const std::string& model, const std::string& title) {
  return c64::templates::source(kind, machine, model, title, QDir::toNativeSeparators(path()).toStdString());
}

bool prepare(bool reset, QString* error) {
  std::string message;
  if (c64::templates::writeDefaults(path().toStdString(), reset, &message)) return true;
  if (error) *error = QString::fromStdString(message);
  return false;
}

bool reveal(QString* error) {
  if (!prepare(false, error)) return false;
  branding::openUrl(QUrl::fromLocalFile(path()));
  return true;
}

}  // namespace templatefolder
