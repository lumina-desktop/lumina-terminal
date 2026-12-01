//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This class saves the history of one terminal in two files:
//    <name>.log        This file contains all the output that the terminal showed.
//                      The bytes are the same as the bytes that the terminal
//                      received (the program "script" does the same). The file
//                      contains the color codes and the cursor codes.
//                      Use "less -R" to read it.
//    <name>.commands   This file contains one line for each command that the user entered.
//                      The format of a line is:
//                      time <tab> user@host <tab> directory <tab> command
//  The format of <name> is: timestamp-host-w<window>-t<tab>-p<pane>
//  The class creates each file when the first data for that file arrives.
//  The class writes the data to the files immediately. As a result, no data
//  is lost when the terminal or the machine stops.
//  The class saves only the text that the terminal showed. If the user types
//  a password and the terminal does not show it, the password is not in the files.
//===========================================
#ifndef _LUMINA_TERMINAL_HISTORY_LOGGER_H
#define _LUMINA_TERMINAL_HISTORY_LOGGER_H

#include <QByteArray>
#include <QFile>
#include <QObject>
#include <QString>

class HistoryLogger : public QObject{
	Q_OBJECT
public:
	//directory: The directory for the files. If the class creates it, only the owner has access.
	//host: The name of this machine.
	//window, tab, pane: The numbers that identify the terminal.
	HistoryLogger(const QString &directory, const QString &host, int window, int tab, int pane, QObject *parent = nullptr);
	~HistoryLogger();

	//This function gives the path of the two files without the file extension.
	QString baseName() const;

public slots:
	void writeOutput(const QByteArray &bytes);
	void writeCommand(const QString &user, const QString &host, const QString &directory, const QString &command);

private:
	QString basePath;
	QFile outputFile;
	QFile commandFile;

	bool openFile(QFile &file, const QString &ending);
};

#endif
