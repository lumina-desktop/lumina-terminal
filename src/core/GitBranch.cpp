//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "GitBranch.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

//This function gives the first line of a small text file.
static QString firstLine(const QString &path){
  QFile file(path);
  if(!file.open(QIODevice::ReadOnly)){ return QString(); }
  return QString::fromUtf8(file.readLine(4096)).trimmed();
}

//The file HEAD contains "ref: refs/heads/<branch>" when a branch is checked out.
//If no branch is checked out, the file contains a commit id.
static QString branchFromHead(const QString &headPath){
  QString line = firstLine(headPath);
  if(line.isEmpty()){ return QString(); }
  if(line.startsWith("ref:")){
    QString reference = line.mid(4).trimmed();
    if(reference.startsWith("refs/heads/")){ return reference.mid(11); }
    return reference.section('/', -1);
  }
  return line.left(7);
}

QString GitBranch::find(const QString &directory){
  if(directory.isEmpty()){ return QString(); }
  QDir current(directory);
  if(!current.exists()){ return QString(); }
  //Go up through the parent directories until a directory has an entry ".git".
  for(int depth = 0; depth < 64; depth++){
    QString gitPath = current.absoluteFilePath(".git");
    QFileInfo info(gitPath);
    if(info.isDir()){
      return branchFromHead(gitPath + "/HEAD");
    }
    if(info.isFile()){
      //Work trees and submodules have a file ".git" that contains "gitdir: <directory>".
      //That directory is the real location of the repository data.
      QString line = firstLine(gitPath);
      if(line.startsWith("gitdir:")){
        QString target = line.mid(7).trimmed();
        if(QDir::isRelativePath(target)){ target = current.absoluteFilePath(target); }
        return branchFromHead(target + "/HEAD");
      }
      return QString();
    }
    if(!current.cdUp()){ break; }
  }
  return QString();
}
