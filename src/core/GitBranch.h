//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This file finds the git branch of a directory. It reads the files of
//  the repository. It does not start the "git" program.
//===========================================
#ifndef _LUMINA_TERMINAL_GIT_BRANCH_H
#define _LUMINA_TERMINAL_GIT_BRANCH_H

#include <QString>

namespace GitBranch{
	//This function gives the name of the branch that is checked out in the repository of "directory".
	//If no branch is checked out, the function gives a short commit id.
	//If the directory is not in a git repository, the function gives an empty text.
	QString find(const QString &directory);
}

#endif
