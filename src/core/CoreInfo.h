//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This file gives information about the core library of the terminal.
//===========================================
#ifndef _LUMINA_TERMINAL_CORE_INFO_H
#define _LUMINA_TERMINAL_CORE_INFO_H

#include <QString>

namespace CoreInfo{
	//This function gives the version of libvterm that the compiler used for the core library.
	//The format is "major.minor.patch".
	QString libvtermVersion();

	//This function creates one emulator instance and then releases it.
	//The function returns true when libvterm is linked and gives the requested size.
	bool emulatorSelfCheck();
}

#endif
