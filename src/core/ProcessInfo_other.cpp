//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This file is for systems without a process reader. On these systems,
//  no facts about a process are known.
//  The terminal still operates. The host, the user and the directory then
//  come only from shell integration and from the prompt text.
//===========================================
#include "ProcessInfo.h"

bool ProcessInfo::readFromSystem(qint64, ProcessDetails &){
  return false;
}
