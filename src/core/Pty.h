//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This class is one pseudo terminal with one child process (usually a shell).
//  All the PTY code that is different between Linux and FreeBSD is in Pty.cpp.
//===========================================
#ifndef _LUMINA_TERMINAL_PTY_H
#define _LUMINA_TERMINAL_PTY_H

#include <QByteArray>
#include <QObject>
#include <QProcessEnvironment>
#include <QSocketNotifier>
#include <QString>
#include <QStringList>
#include <QTimer>

class Pty : public QObject{
	Q_OBJECT
public:
	Pty(QObject *parent = nullptr);
	~Pty();

	//This function starts "program" (absolute path) on a new PTY. It returns false when the program did not start.
	bool start(const QString &program, const QStringList &arguments, const QString &directory,
			const QProcessEnvironment &environment, int rows, int columns);

	bool isRunning() const;

	//This function sends bytes to the program (keyboard input).
	void write(const QByteArray &bytes);

	//This function tells the program the new size of the terminal.
	void resize(int rows, int columns, int pixelWidth, int pixelHeight);

	//The process id of the program that start() started (the shell). The value is -1 when the program is not in operation.
	qint64 processId() const;

	//The process group that owns the terminal at this time. It is equal to processId()
	//while the shell waits at its prompt. The value is -1 when the group is not known.
	qint64 foregroundProcessGroup() const;

	//This function stops the program immediately (hang up, then kill). Use it when the terminal closes.
	void terminate();

signals:
	void dataReceived(QByteArray bytes); //The output of the program.
	void finished(int exitCode);         //The program stopped.

private slots:
	void readReady();
	void writeReady();
	void checkChildExit();

private:
	int masterFd;
	qint64 childPid;
	QSocketNotifier *readNotifier;
	QSocketNotifier *writeNotifier;
	QTimer *exitTimer;
	QByteArray pendingWrite;

	void closeMaster();
};

#endif
