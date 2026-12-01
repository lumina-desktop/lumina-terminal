//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  These functions search the saved history files for a text. Refer to HistoryLogger.h for the files.
//===========================================
#ifndef _LUMINA_TERMINAL_HISTORY_SEARCH_H
#define _LUMINA_TERMINAL_HISTORY_SEARCH_H

#include <QByteArray>
#include <QList>
#include <QString>

struct HistoryMatch{
	QString file;       //The full path of the file.
	int lineNumber = 0; //The line number. The first line has the number 1.
	QString text;       //The line without the color codes and the cursor codes.
};

namespace HistorySearch{
	//This function gives the lines in the files of "directory" that contain "text".
	//The search ignores the difference between upper case and lower case.
	//The newest files come first. The function gives a maximum of "limit" matches.
	QList<HistoryMatch> search(const QString &directory, const QString &text, int limit);

	//This function removes the color codes, cursor codes and title codes of a terminal from the saved output.
	QString plainText(const QByteArray &output);

	//This function gives the space that all the files in the directory use, in bytes.
	qint64 directorySize(const QString &directory);
}

#endif
