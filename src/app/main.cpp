//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include <QByteArray>
#include <QDir>
#include <QStringList>
#include <QVector>

#include <LuminaSingleApplication.h>
#include <LuminaThemes.h>

#include "MainWindow.h"
#include "SessionManager.h"
#include "SessionStore.h"
#include "Settings.h"

//This option carries the directory in which the user started the program.
static const QString directoryOption = "--working-directory=";

static QString directoryFromArguments(const QStringList &arguments){
  for(const QString &argument : arguments){
    if(argument.startsWith(directoryOption)){ return argument.mid(directoryOption.length()); }
  }
  return QDir::homePath();
}

int main(int argc, char *argv[]){
  LTHEME::LoadCustomEnvSettings();

  //Only one process runs for each user. A second start gives its arguments to the first
  //process and then stops. The program adds its start directory to the arguments.
  //As a result, the new window opens in that directory.
  QByteArray directoryArgument = QString(directoryOption + QDir::currentPath()).toLocal8Bit();
  QVector<char*> arguments;
  for(int index = 0; index < argc; index++){ arguments << argv[index]; }
  arguments << directoryArgument.data();
  int argumentCount = arguments.length();
  arguments << nullptr;

  LSingleApplication app(argumentCount, arguments.data(), "lumina-terminal");
  if(!app.isPrimaryProcess()){
    //The first process opens the window.
    return 0;
  }

  Settings settings;
  //The session manager opens the windows of the last session again.
  //If there are no saved windows, it opens a first window.
  SessionManager session(&settings, SessionStore());
  session.start(QDir::currentPath());

  //The arguments of a second start of the program arrive here.
  //The program then opens a new window.
  QObject::connect(&app, &LSingleApplication::InputsAvailable, &app, [&session](QStringList inputs){
    session.openWindow(directoryFromArguments(inputs));
  });

  return app.exec();
}
