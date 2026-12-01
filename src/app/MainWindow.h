//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This class is one terminal window. The window has a row of tabs, a clock
//  at the top right, and the actions with their keyboard shortcuts.
//  Each tab holds a TabPage.
//  This class is only a host. The code in src/core and src/session must not depend on it.
//===========================================
#ifndef _LUMINA_TERMINAL_MAIN_WINDOW_H
#define _LUMINA_TERMINAL_MAIN_WINDOW_H

#include <QAction>
#include <QLabel>
#include <QList>
#include <QMainWindow>
#include <QMenu>
#include <QMimeData>
#include <QTabWidget>
#include <QTimer>

#include "LayoutModel.h"
#include "Settings.h"

class FindBar;
class TabBarStyle;
class TabPage;
class TerminalWidget;

class MainWindow : public QMainWindow{
	Q_OBJECT
public:
	//The constructor makes an empty window. Use addTab() or addPage() to fill the window.
	MainWindow(Settings *settings, QWidget *parent = nullptr);
	~MainWindow();

	//This function creates a window with one tab, shows the window and returns it.
	//The window deletes itself when the user closes it.
	static MainWindow* openWindow(Settings *settings, const QString &directory);
	//This function does the same from a saved layout.
	//The layout gives the tabs, the split views and the size of the window.
	static MainWindow* openWindow(Settings *settings, const WindowLayout &layout);

	//This function returns the data that the program saves for this window:
	//- the tabs
	//- the split views
	//- the directories
	//- the size
	WindowLayout exportLayout() const;

	//This function adds a new tab with a shell in "directory".
	TabPage* addTab(const QString &directory);
	//This function adds an existing page to this window (a tab that the user detached from a different window).
	void addPage(TabPage *page);

	int tabCount() const;
	TabPage* pageAt(int index) const;
	TabPage* currentPage() const;
	TerminalWidget* currentTerminal() const;

	//This function moves a tab of this window to a different window.
	//The programs in the tab continue to run.
	//If the tab was the last tab, this window closes.
	void movePageTo(TabPage *page, MainWindow *target);
	//This function returns the other terminal windows that are open.
	QList<MainWindow*> otherWindows() const;
	//This function returns the data that a tab carries during a drag operation.
	//The window that receives the drop uses the data to find the tab.
	//The caller owns the result.
	QMimeData* tabMimeData(TabPage *page) const;

	//This function opens a new tab and connects to a saved ssh target in that tab.
	TabPage* openSshTab(const QString &target);
	//This function returns the text that the tab of a page shows.
	//The text is the title, and the git branch when the setting is on.
	QString tabTextOf(TabPage *page) const;

public slots:
	void showAndRaise();
	void newTab();
	void newWindow();
	void splitLeftRight();
	void splitTopBottom();
	void closeCurrentTerminal();
	//This slot moves the current tab into a new window and returns that window.
	//If there is only one tab, the slot returns nullptr.
	MainWindow* detachCurrentTab();
	void nextTab();
	void previousTab();
	void moveTabLeft();
	void moveTabRight();
	void focusLeft();
	void focusRight();
	void focusAbove();
	void focusBelow();
	void enlargeFont();
	void shrinkFont();
	void resetFont();
	void clearScrollbackAndReset();
	void toggleFullScreen();
	void showSettings();
	void showSshSettings();
	//This slot shows the find bar for the current terminal.
	void showFindBar();
	//This slot opens the window that searches the saved history files.
	void showHistorySearch();

signals:
	void layoutChanged();                    //A value that the program saves with the session changed.
	void windowOpened(MainWindow *window);   //This window created a different window (new window or detach).
	void closing(MainWindow *window);        //The user closes this window.
	void quitRequested();                    //The user wants to stop the program and all its windows.

protected:
	void closeEvent(QCloseEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	//The event filter monitors the tab row. The user can move a tab out of the tab row.
	//The tab then becomes a new window, or it goes into the window where the user drops it.
	bool eventFilter(QObject *watched, QEvent *event) override;
	//These events occur when the user moves a tab from a terminal window to this window.
	void dragEnterEvent(QDragEnterEvent *event) override;
	void dropEvent(QDropEvent *event) override;

private slots:
	void tabCloseRequested(int index);
	void currentTabChanged(int index);
	void pageTitleChanged();
	void pageSessionChanged();
	void pageFinished();
	void settingsChanged(QString key);
	void updateClock();
	void findRequested(QString text, bool backward, bool caseSensitive);
	void findBarClosed();
	void historySearchRequested(QString text);

private:
	Settings *settings;
	int windowNumber; //The program gives numbers to the windows in the sequence of their creation.
	QTabWidget *tabs;
	FindBar *findBar;
	TabBarStyle *tabStyle; //This style draws the git branch of a tab text in a color of its own.
	QMenu *sshMenu;
	bool tabPressed; //The user pushed the mouse button on a tab and did not release it.
	bool tabDragQueued; //A call of startTabDrag() is in the event queue.

	//The tab is out of the tab row and the user holds the button.
	//This function starts a drag operation for the tab.
	//The window system sends the drop to the window where the user drops the tab.
	void startTabDrag();

	QMenu *moveTabMenu; //The menu of the other windows. The user can move the current tab to one of them.

	void rebuildSshMenu();
	void rebuildMoveTabMenu();
	//This function returns the other terminal window at a point of the screen.
	//If there is no window at the point, the function returns nullptr.
	MainWindow* windowAt(const QPoint &screenPoint) const;
	//This function returns the text for a tab.
	//The text is the title, and the git branch when the setting is on.
	QString tabText(TabPage *page) const;
	QLabel *clockLabel;
	QTimer *clockTimer;
	QList<QAction*> contextMenuActions; //The actions that the right click menu of each terminal shows.

	QAction* createAction(const QString &text, const QString &iconName, const QList<QKeySequence> &shortcuts, void (MainWindow::*slot)());
	QAction* createSeparator();
	void updateTab(TabPage *page);
	void moveCurrentTab(int offset);
	void changeFontSize(int difference);
	bool mayClose(int busyCount);
};

#endif
