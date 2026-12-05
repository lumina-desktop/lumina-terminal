//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "SessionStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

SessionStore::SessionStore(){
  path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/lumina-desktop/lumina-terminal-session.json";
}

SessionStore::SessionStore(const QString &filePath){
  path = filePath;
}

QString SessionStore::filePath() const{
  return path;
}

bool SessionStore::save(const SessionLayout &layout) const{
  QDir().mkpath(QFileInfo(path).absolutePath());
  QSaveFile file(path);
  if(!file.open(QIODevice::WriteOnly)){ return false; }
  //The file contains directories and command lines. Only the owner of the file can read it and write it.
  file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
  file.write(QJsonDocument(layout.toJson()).toJson(QJsonDocument::Indented));
  return file.commit();
}

SessionLayout SessionStore::load() const{
  QFile file(path);
  if(!file.open(QIODevice::ReadOnly)){ return SessionLayout(); }
  QJsonDocument document = QJsonDocument::fromJson(file.readAll());
  if(!document.isObject()){ return SessionLayout(); }
  return SessionLayout::fromJson(document.object());
}
