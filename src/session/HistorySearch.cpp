//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "HistorySearch.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

QList<HistoryMatch> HistorySearch::search(const QString &directory, const QString &text, int limit){
  QList<HistoryMatch> matches;
  if(text.isEmpty()){ return matches; }
  QDir historyDirectory(directory);
  //The file names start with the time. As a result, a reverse sort by name gives the newest files first.
  QStringList files = historyDirectory.entryList(QStringList() << "*.log" << "*.commands", QDir::Files, QDir::Name | QDir::Reversed);
  for(const QString &name : files){
    QFile file(historyDirectory.absoluteFilePath(name));
    if(!file.open(QIODevice::ReadOnly)){ continue; }
    const QStringList lines = plainText(file.readAll()).split('\n');
    for(int index = 0; index < lines.length(); index++){
      if(!lines.at(index).contains(text, Qt::CaseInsensitive)){ continue; }
      HistoryMatch match;
      match.file = file.fileName();
      match.lineNumber = index + 1;
      match.text = lines.at(index).trimmed();
      matches << match;
      if(matches.length() >= limit){ return matches; }
    }
  }
  return matches;
}

QString HistorySearch::plainText(const QByteArray &output){
  QString text = QString::fromUtf8(output);
  //OSC: escape ] and then text. The bell character or escape backslash ends the sequence.
  //Titles and shell integration use OSC.
  static const QRegularExpression oscPattern("\\x1b\\][^\\x07\\x1b]*(\\x07|\\x1b\\\\)");
  //CSI: escape [ and then parameters and a letter. Colors, cursor movement and erase operations use CSI.
  static const QRegularExpression csiPattern("\\x1b\\[[0-9;:?<=>!]*[ -/]*[@-~]");
  //The other escape sequences have two or three characters. Character sets and keypad modes use them.
  static const QRegularExpression escapePattern("\\x1b[()*+][0-9A-Za-z]|\\x1b[^\\[\\]]");
  text.remove(oscPattern);
  text.remove(csiPattern);
  text.remove(escapePattern);
  //A line that the terminal drew again ends with a carriage return. The function keeps one line break.
  text.replace("\r\n", "\n");
  text.remove('\r');
  //The function removes the other control characters, but not the tab and the line break.
  static const QRegularExpression controlPattern("[\\x00-\\x08\\x0b-\\x1f\\x7f]");
  text.remove(controlPattern);
  return text;
}

qint64 HistorySearch::directorySize(const QString &directory){
  qint64 total = 0;
  const QFileInfoList files = QDir(directory).entryInfoList(QDir::Files | QDir::Hidden);
  for(const QFileInfo &info : files){ total += info.size(); }
  return total;
}
