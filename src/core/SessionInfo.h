//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This class holds the connection data of one terminal:
//   - The host.
//   - The user.
//   - The directory.
//   - If the user is root.
//   - If the host is a different machine.
//
//  The class combines four sources:
//   1. Shell integration. The shell reports the user, the host and the
//      directory with escape sequences (OSC 7 and OSC 1337). This source
//      is exact. It also works through ssh.
//   2. The local process on the terminal. This source gives the user and
//      the directory of the process. For ssh, it also gives the target on
//      the command line. This source needs no setup.
//   3. The prompt text on the cursor line ("user@host ... #"). The class
//      uses this source when a program (for example ssh or su) is between
//      the terminal and the shell.
//   4. The window title, when a shell sets it to "user@host:directory".
//      Many shells do this by default. The class uses this source in the
//      same condition as the prompt. It is the only source for the
//      directory of a root shell that sudo started.
//  For the host, the user and the directory, the class uses the first
//  source that has a value. The sequence is 1, 4, 3, 2.
//  For "root", one source that reports root is sufficient.
//===========================================
#ifndef _LUMINA_TERMINAL_SESSION_INFO_H
#define _LUMINA_TERMINAL_SESSION_INFO_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>

#include "ProcessInfo.h"

//The positions of the parts of a prompt in a line of text. A position is a character count.
struct PromptMatch{
	bool valid = false;
	QString user;
	QString host;
	bool root = false;      //True when the prompt ends with "#" or the user is root.
	int userStart = 0;
	int hostStart = 0;
	int markPosition = 0;   //The position of the final "#", "$", "%" or ">".
	QString branch;         //The git branch, when the prompt ends with " (branch)" before the mark.
	int branchStart = 0;
};

class SessionInfo : public QObject{
	Q_OBJECT
public:
	SessionInfo(QObject *parent = nullptr);

	QString localHostName() const;
	QString host() const;
	QString user() const;
	//The directory on host(). The value is empty when the directory is not known (remote host without shell integration).
	QString workingDirectory() const;
	//The directory of the process on this machine. The program uses it to start the terminal again in the same directory.
	QString localDirectory() const;
	bool isRoot() const;
	bool isRemote() const;
	//The command line of the ssh program that is in operation. The value is empty when there is no ssh program.
	QString sshCommand() const;
	//The command line of the program that owns the terminal (examples: "top", "ssh host", "vim notes.txt").
	//The value is empty when the shell of the terminal waits for a command.
	QString runningCommand() const;
	//True while the values come from shell integration.
	bool hasShellIntegration() const;

	// --- Inputs, called by the terminal widget ---
	//This function receives an escape sequence of the shell. foregroundProcessId is the process that owned the terminal at that time.
	void handleOsc(int command, const QByteArray &payload, qint64 foregroundProcessId);
	//This function receives the window title that a program set.
	void handleTitle(const QString &title, qint64 foregroundProcessId);
	//The parameter "shell" is the program that the terminal started. The parameter "foreground" is the program that owns the terminal now.
	void update(const ProcessDetails &shell, const ProcessDetails &foreground, const QString &cursorLine);

	//The name of this machine. The class reads it from the system. The tests set their own name.
	void setLocalHostName(const QString &name);

	// --- Helpers (public for the tests) ---
	//This function finds the target of an ssh command line. It returns false when the command line gives no host.
	static bool parseSshArguments(const QStringList &arguments, QString &user, QString &host);
	//This function reads "user@host ... $" from the start of a line. "root" becomes true when the prompt ends with "#" or the user is root.
	static bool readPrompt(const QString &line, QString &user, QString &host, bool &root);
	//This function does the same. It also gives the positions of the parts in the line.
	static PromptMatch matchPrompt(const QString &line);
	//This function gives the color tone (hue, 0-359) for a host name. The same name always gives the same
	//tone. The function does not use the tones near red, because red is only for root.
	static int hostHue(const QString &host);
	//This function joins arguments into one command line. A shell reads this line as the same arguments.
	static QString quoteArguments(const QStringList &arguments);
	//This function gives the command line that the terminal can type to start a program again.
	//The result is empty when it is not safe or not possible to type the arguments.
	static QString commandLine(const QStringList &arguments);
	//This function compares host names without their domain. Example: "apollo" equals "apollo.example.org".
	static bool sameHost(const QString &first, const QString &second);

signals:
	void changed();

private:
	//The data that a source reported, and the foreground process for which the source reported it.
	//The values are not valid when a different process owns the terminal.
	struct Report{
		qint64 processId = -1;
		QString user;
		QString host;
		QString directory;
		bool root = false;
	};

	QString ownHostName; //The name of this machine.
	Report integrationReport;
	Report titleReport;
	Report promptReport;

	//The current values.
	QString currentHost;
	QString currentUser;
	QString currentDirectory;
	QString currentLocalDirectory;
	QString currentSshCommand;
	QString currentRunningCommand;
	bool currentRoot;
	bool currentRemote;
	bool currentIntegration;
};

#endif
