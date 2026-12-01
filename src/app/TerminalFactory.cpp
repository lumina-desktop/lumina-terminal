//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "TerminalFactory.h"

#include <QCoreApplication>
#include <QDir>

TerminalOptions TerminalFactory::options(const Settings *settings, const QPalette &palette){
  TerminalOptions result = TerminalOptions::defaults(palette);
  if(!settings->fontFamily().isEmpty()){ result.font.setFamily(settings->fontFamily()); }
  if(settings->fontSize() > 0){ result.font.setPointSize(settings->fontSize()); }
  result.scrollbackLines = settings->scrollbackLines();
  result.opacity = settings->opacityEnabled() ? settings->opacity() : 1.0;
  result.identityColors = settings->identityColors();
  result.cursorBlink = settings->cursorBlink();
  result.gitBranchInPrompt = settings->gitBranchInPrompt();
  //The colors that the user chose replace the built-in colors.
  for(int index = 0; index < 16; index++){
    if(settings->paletteColor(index).isValid()){ result.palette[index] = settings->paletteColor(index); }
  }
  if(settings->rootColor().isValid()){ result.rootColor = settings->rootColor(); }
  if(settings->shellIntegration()){ result.shellIntegrationDirectory = shellIntegrationDirectory(); }
  return result;
}

QString TerminalFactory::shellIntegrationDirectory(){
  //If the program starts from the build directory (development), use the scripts of the source tree.
  QString sourceCopy = QString(LUMINA_TERMINAL_SOURCE_DIR) + "/shell-integration";
  bool runFromBuild = QDir(QCoreApplication::applicationDirPath()).absolutePath().startsWith(QDir(QString(LUMINA_TERMINAL_BUILD_DIR)).absolutePath());
  if(runFromBuild && QDir(sourceCopy).exists()){ return sourceCopy; }
  QString installedCopy = QString(LUMINA_TERMINAL_DATA_DIR) + "/shell-integration";
  if(QDir(installedCopy).exists()){ return installedCopy; }
  return QString(); //There are no scripts. The terminal does not load shell integration automatically.
}
