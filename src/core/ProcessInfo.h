//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This file gives the facts about a process that is in operation. The
//  program reads the facts from the operating system.
//  The part that is different for each system is in ProcessInfo_<system>.cpp.
//  CMake builds only one of those files.
//===========================================
#ifndef _LUMINA_TERMINAL_PROCESS_INFO_H
#define _LUMINA_TERMINAL_PROCESS_INFO_H

#include <QString>
#include <QStringList>

struct ProcessDetails{
	bool valid = false;        //false: the process does not exist or the program cannot read it.
	qint64 processId = -1;
	qint64 userId = -1;        //The effective user id. 0 means that the process operates as root.
	QString userName;
	QString programName;       //The name without the directory, for example "bash" or "ssh".
	QStringList arguments;     //The full command line. The program is the first item.
	QString workingDirectory;  //The value is empty when the program cannot read it (process of a different user).
};

namespace ProcessInfo{
	ProcessDetails details(qint64 processId);

	//Each operating system has one implementation of this function. The function fills userId, arguments and workingDirectory.
	//It also fills programName as a fallback name. It returns false when it cannot read the process.
	bool readFromSystem(qint64 processId, ProcessDetails &details);
}

#endif
