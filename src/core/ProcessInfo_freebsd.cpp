//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  FreeBSD: the process facts come from the kern.proc sysctl tree.
//===========================================
#include "ProcessInfo.h"

#include <QByteArray>
#include <QFile>

#include <sys/param.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/user.h>

bool ProcessInfo::readFromSystem(qint64 processId, ProcessDetails &details){
  //Read the user id and the short program name.
  struct kinfo_proc processEntry;
  size_t length = sizeof(processEntry);
  int processName[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, static_cast<int>(processId) };
  if(sysctl(processName, 4, &processEntry, &length, nullptr, 0) != 0 || length == 0){ return false; }
  details.userId = processEntry.ki_uid; //The effective user id.
  details.programName = QString::fromLocal8Bit(processEntry.ki_comm);

  //Zero bytes separate the arguments.
  QByteArray argumentBuffer(65536, '\0');
  length = argumentBuffer.size();
  int argumentName[4] = { CTL_KERN, KERN_PROC, KERN_PROC_ARGS, static_cast<int>(processId) };
  if(sysctl(argumentName, 4, argumentBuffer.data(), &length, nullptr, 0) == 0 && length > 0){
    argumentBuffer.truncate(length);
    QList<QByteArray> parts = argumentBuffer.split('\0');
    if(!parts.isEmpty() && parts.last().isEmpty()){ parts.removeLast(); }
    for(const QByteArray &part : parts){ details.arguments << QString::fromLocal8Bit(part); }
  }

  //Read the working directory. The program cannot read it for processes of other users.
  struct kinfo_file directoryEntry;
  length = sizeof(directoryEntry);
  int directoryName[4] = { CTL_KERN, KERN_PROC, KERN_PROC_CWD, static_cast<int>(processId) };
  if(sysctl(directoryName, 4, &directoryEntry, &length, nullptr, 0) == 0 && length > 0){
    details.workingDirectory = QFile::decodeName(directoryEntry.kf_path);
  }
  return true;
}
