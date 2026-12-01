//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  Linux: the process facts come from the /proc file system.
//===========================================
#include "ProcessInfo.h"

#include <QFile>

bool ProcessInfo::readFromSystem(qint64 processId, ProcessDetails &details){
  QString directory = QString("/proc/%1").arg(processId);

  //The line "Uid:" contains four user ids in this sequence: real, effective, saved and file system.
  QFile statusFile(directory + "/status");
  if(!statusFile.open(QIODevice::ReadOnly)){ return false; }
  bool userFound = false;
  const QList<QByteArray> lines = statusFile.readAll().split('\n');
  for(const QByteArray &line : lines){
    if(line.startsWith("Name:")){
      details.programName = QString::fromLocal8Bit(line.mid(5).trimmed());
    }else if(line.startsWith("Uid:")){
      const QList<QByteArray> numbers = line.mid(4).simplified().split(' ');
      if(numbers.length() >= 2){
        details.userId = numbers.at(1).toLongLong();
        userFound = true;
      }
    }
  }
  if(!userFound){ return false; }

  //Zero bytes separate the arguments.
  QFile argumentFile(directory + "/cmdline");
  if(argumentFile.open(QIODevice::ReadOnly)){
    QList<QByteArray> parts = argumentFile.readAll().split('\0');
    if(!parts.isEmpty() && parts.last().isEmpty()){ parts.removeLast(); }
    for(const QByteArray &part : parts){ details.arguments << QString::fromLocal8Bit(part); }
  }

  //This is a link to the working directory. The program cannot read it for processes of other users.
  details.workingDirectory = QFile::symLinkTarget(directory + "/cwd");
  return true;
}
