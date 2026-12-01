//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "ProcessInfo.h"

#include <pwd.h>
#include <sys/types.h>

ProcessDetails ProcessInfo::details(qint64 processId){
  ProcessDetails result;
  if(processId <= 0){ return result; }
  result.processId = processId;
  if(!readFromSystem(processId, result)){ return result; }
  result.valid = true;

  struct passwd *entry = getpwuid(static_cast<uid_t>(result.userId));
  if(entry != nullptr){ result.userName = QString::fromLocal8Bit(entry->pw_name); }
  else{ result.userName = QString::number(result.userId); }

  if(!result.arguments.isEmpty()){
    //"/usr/bin/ssh" becomes "ssh". The system starts a login shell as "-bash".
    QString name = result.arguments.first().section('/', -1);
    if(name.startsWith('-')){ name.remove(0, 1); }
    if(!name.isEmpty()){ result.programName = name; }
  }
  return result;
}
