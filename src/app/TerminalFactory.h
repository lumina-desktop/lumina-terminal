//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  These functions make the options of a terminal widget from the saved settings.
//===========================================
#ifndef _LUMINA_TERMINAL_FACTORY_H
#define _LUMINA_TERMINAL_FACTORY_H

#include <QPalette>
#include <QString>

#include "Settings.h"
#include "TerminalOptions.h"

namespace TerminalFactory{
	//This function gives the options for a terminal. The theme colors come from the palette.
	//All other options come from the settings.
	TerminalOptions options(const Settings *settings, const QPalette &palette);

	//This function gives the directory that contains the shell integration scripts.
	//If the function cannot find the directory, the result is empty.
	QString shellIntegrationDirectory();
}

#endif
