//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "HistoryLogger.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>

HistoryLogger::HistoryLogger(const QString &directory, const QString &host, int window, int tab, int pane, QObject *parent) : QObject(parent){
  //The file name gets only the letters, digits, dots and hyphens of the host name.
  QString safeHost;
  for(const QChar &character : host){
    if(character.isLetterOrNumber() || character == '.' || character == '-'){ safeHost.append(character); }
  }
  if(safeHost.isEmpty()){ safeHost = "localhost"; }
  QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
  basePath = QString("%1/%2-%3-w%4-t%5-p%6").arg(directory, timestamp, safeHost).arg(window).arg(tab).arg(pane);
  //After a restart, two terminals can start in the same second with the same numbers.
  //The function then adds a number to the name to make the names different.
  int extra = 1;
  QString candidate = basePath;
  while(QFile::exists(candidate + ".log") || QFile::exists(candidate + ".commands")){
    extra++;
    candidate = QString("%1-%2").arg(basePath).arg(extra);
  }
  basePath = candidate;
}

HistoryLogger::~HistoryLogger(){
}

QString HistoryLogger::baseName() const{
  return basePath;
}

void HistoryLogger::writeOutput(const QByteArray &bytes){
  if(bytes.isEmpty()){ return; }
  if(!outputFile.isOpen() && !openFile(outputFile, ".log")){ return; }
  outputFile.write(bytes);
}

void HistoryLogger::writeCommand(const QString &user, const QString &host, const QString &directory, const QString &command){
  if(command.isEmpty()){ return; }
  if(!commandFile.isOpen() && !openFile(commandFile, ".commands")){ return; }
  //Each command is one line. A tab or a line break in a field makes the format incorrect, and the function replaces them.
  QString cleanCommand = command;
  cleanCommand.replace('\n', "\\n");
  cleanCommand.replace('\t', ' ');
  QString cleanDirectory = directory;
  cleanDirectory.replace('\t', ' ');
  cleanDirectory.replace('\n', ' ');
  QString line = QString("%1\t%2@%3\t%4\t%5\n").arg(QDateTime::currentDateTime().toString(Qt::ISODate), user, host, cleanDirectory, cleanCommand);
  commandFile.write(line.toUtf8());
}

// === PRIVATE ===
bool HistoryLogger::openFile(QFile &file, const QString &ending){
  QString directory = QFileInfo(basePath).absolutePath();
  if(!QDir(directory).exists()){
    if(!QDir().mkpath(directory)){ return false; }
    //Only the owner has access to a new history directory.
    QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
  }
  file.setFileName(basePath + ending);
  //The file has no buffer. Each write operation goes to the file immediately.
  if(!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Unbuffered)){ return false; }
  file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
  return true;
}
