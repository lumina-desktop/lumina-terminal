//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This class writes the layout of the session to a file and reads the layout from the file.
//===========================================
#ifndef _LUMINA_TERMINAL_SESSION_STORE_H
#define _LUMINA_TERMINAL_SESSION_STORE_H

#include <QString>

#include "LayoutModel.h"

class SessionStore{
public:
	//This constructor uses the session file of the user.
	//The path is <config directory>/lumina-desktop/lumina-terminal-session.json.
	SessionStore();
	//This constructor uses a session file at the given path. The tests use it.
	SessionStore(const QString &filePath);

	QString filePath() const;

	//This function replaces the file in one step. As a result, a failure during the write operation cannot leave an incomplete file.
	bool save(const SessionLayout &layout) const;
	//This function gives an empty layout if there is no file or if it cannot read the file.
	SessionLayout load() const;

private:
	QString path;
};

#endif
