//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  The session manager has a list of all open windows. It saves the layout
//  of the windows after each change. At the next start of the program,
//  it opens the windows again.
//
//  The rules for the contents of the session are:
//   - If more than one window is open and the user closes a window,
//     the session manager removes that window from the session.
//   - The last window stays in the session. When the user closes it,
//     the program stops. The next start opens that window again.
//   - "Quit" keeps each window that is open at that moment.
//   - If the user stopped the last shell of a window with "exit",
//     that window does not stay in the session.
//  The session manager writes the file again a short time after each change.
//  As a result, if an external event stops the session (for example a logout
//  or a power loss), the next start restores the last saved layout.
//===========================================
#ifndef _LUMINA_TERMINAL_SESSION_MANAGER_H
#define _LUMINA_TERMINAL_SESSION_MANAGER_H

#include <QList>
#include <QObject>
#include <QTimer>

#include "LayoutModel.h"
#include "SessionStore.h"
#include "Settings.h"

class MainWindow;

class SessionManager : public QObject{
	Q_OBJECT
public:
	SessionManager(Settings *settings, const SessionStore &store, QObject *parent = nullptr);

	//This function opens the saved windows. If there are no saved windows, or if
	//the restore setting is off, it opens one new window in "directory".
	void start(const QString &directory);
	//This function opens one more window with a shell in "directory".
	MainWindow* openWindow(const QString &directory);

	QList<MainWindow*> windows() const;
	//This function gives the layout of all open windows, the same as saveNow() writes it at this time.
	SessionLayout currentLayout() const;

public slots:
	void saveNow();
	//This slot saves all windows and then closes them. As a result, the program stops.
	void quit();

private slots:
	void scheduleSave();
	void windowOpened(MainWindow *window);
	void windowClosing(MainWindow *window);

private:
	Settings *settings;
	SessionStore store;
	QList<MainWindow*> openWindows;
	QTimer *saveTimer;
	bool ended; //The last save of the session is complete. Do not write the saved file again.

	void adopt(MainWindow *window);
};

#endif
