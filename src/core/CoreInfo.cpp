//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "CoreInfo.h"

#include <vterm.h>

QString CoreInfo::libvtermVersion(){
  return QString("%1.%2.%3").arg(VTERM_VERSION_MAJOR).arg(VTERM_VERSION_MINOR).arg(VTERM_VERSION_PATCH);
}

bool CoreInfo::emulatorSelfCheck(){
  const int wantedRows = 24;
  const int wantedCols = 80;
  VTerm *emulator = vterm_new(wantedRows, wantedCols);
  if(emulator == nullptr){ return false; }
  int rows = 0;
  int cols = 0;
  vterm_get_size(emulator, &rows, &cols);
  vterm_free(emulator);
  return (rows == wantedRows && cols == wantedCols);
}
