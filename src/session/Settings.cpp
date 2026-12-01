//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "Settings.h"

#include <QDir>

Settings::Settings(QObject *parent) : QObject(parent){
  store = new QSettings("lumina-desktop", "lumina-terminal", this);
}

Settings::Settings(const QString &filePath, QObject *parent) : QObject(parent){
  store = new QSettings(filePath, QSettings::IniFormat, this);
}

QString Settings::fontFamily() const{ return value("font/family", QString()).toString(); }
void Settings::setFontFamily(const QString &family){ setValue("font/family", family); }

int Settings::fontSize() const{ return qBound(0, value("font/size", 0).toInt(), 200); }
void Settings::setFontSize(int points){ setValue("font/size", qBound(0, points, 200)); }

int Settings::scrollbackLines() const{ return qBound(0, value("scrollback/lines", 1000).toInt(), 1000000); }
void Settings::setScrollbackLines(int lines){ setValue("scrollback/lines", qBound(0, lines, 1000000)); }

bool Settings::opacityEnabled() const{ return value("appearance/opacity_enabled", false).toBool(); }
void Settings::setOpacityEnabled(bool enabled){ setValue("appearance/opacity_enabled", enabled); }

double Settings::opacity() const{ return qBound(0.1, value("appearance/opacity", 0.85).toDouble(), 1.0); }
void Settings::setOpacity(double newOpacity){ setValue("appearance/opacity", qBound(0.1, newOpacity, 1.0)); }

bool Settings::identityColors() const{ return value("identity/colors", true).toBool(); }
void Settings::setIdentityColors(bool enabled){ setValue("identity/colors", enabled); }

bool Settings::shellIntegration() const{ return value("shell/integration", true).toBool(); }
void Settings::setShellIntegration(bool enabled){ setValue("shell/integration", enabled); }

bool Settings::showClock() const{ return value("clock/show", true).toBool(); }
void Settings::setShowClock(bool show){ setValue("clock/show", show); }

QString Settings::clockFormat() const{ return value("clock/format", "HH:mm").toString(); }
void Settings::setClockFormat(const QString &format){ setValue("clock/format", format); }

bool Settings::confirmClose() const{ return value("window/confirm_close", true).toBool(); }
void Settings::setConfirmClose(bool confirm){ setValue("window/confirm_close", confirm); }

bool Settings::restoreSession() const{ return value("session/restore", true).toBool(); }
void Settings::setRestoreSession(bool restore){ setValue("session/restore", restore); }

QStringList Settings::sshTargets() const{
  //The function stores the targets as one text with one line for each target.
  //The format of the settings file reads a list with only one entry as plain text.
  //One text for all targets prevents this problem.
  QStringList targets = value("ssh/targets", QString()).toString().split('\n', Qt::SkipEmptyParts);
  for(QString &target : targets){ target = target.trimmed(); }
  targets.removeAll(QString());
  return targets;
}

void Settings::setSshTargets(const QStringList &targets){
  QStringList cleaned;
  for(const QString &target : targets){
    //Each target is one line. A target must not contain a line break.
    QString text = target.simplified();
    if(!text.isEmpty() && !cleaned.contains(text)){ cleaned << text; }
  }
  setValue("ssh/targets", cleaned.join('\n'));
}

bool Settings::showGitBranch() const{ return value("git/show_branch", false).toBool(); }
void Settings::setShowGitBranch(bool show){ setValue("git/show_branch", show); }

bool Settings::gitBranchInPrompt() const{ return value("git/branch_in_prompt", false).toBool(); }
void Settings::setGitBranchInPrompt(bool show){ setValue("git/branch_in_prompt", show); }

bool Settings::historyEnabled() const{ return value("history/enabled", false).toBool(); }
void Settings::setHistoryEnabled(bool enabled){ setValue("history/enabled", enabled); }

QString Settings::historyDirectory() const{
  QString directory = value("history/directory", QString()).toString();
  if(directory.isEmpty()){ directory = QDir::homePath() + "/.lterm"; }
  return directory;
}
void Settings::setHistoryDirectory(const QString &directory){ setValue("history/directory", directory); }

bool Settings::cursorBlink() const{ return value("appearance/cursor_blink", false).toBool(); }
void Settings::setCursorBlink(bool blink){ setValue("appearance/cursor_blink", blink); }

QColor Settings::paletteColor(int index) const{
  QString name = value(QString("colors/color%1").arg(index), QString()).toString();
  return name.isEmpty() ? QColor() : QColor(name);
}
void Settings::setPaletteColor(int index, const QColor &color){
  if(index < 0 || index > 15){ return; }
  setValue(QString("colors/color%1").arg(index), color.isValid() ? color.name() : QString());
}

QColor Settings::rootColor() const{
  QString name = value("colors/root", QString()).toString();
  return name.isEmpty() ? QColor() : QColor(name);
}
void Settings::setRootColor(const QColor &color){
  setValue("colors/root", color.isValid() ? color.name() : QString());
}

// === PRIVATE ===
QVariant Settings::value(const QString &key, const QVariant &fallback) const{
  return store->value(key, fallback);
}

void Settings::setValue(const QString &key, const QVariant &newValue){
  //The function saves a value and sends changed() only if the value is different from the stored value.
  //The file gives each value as text. As a result, the function compares the text of the two values.
  if(store->contains(key) && store->value(key).toString() == newValue.toString()){ return; }
  store->setValue(key, newValue);
  emit changed(key);
}
