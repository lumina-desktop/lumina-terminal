//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This class is the content of one tab. The content is one terminal, or
//  two or more terminals in split views.
//  The splits make a tree of QSplitter widgets. The terminals are the leaves of the tree.
//  A page does not know the window that contains it. As a result, the program
//  can move a page to a different window (detach). The programs of the page continue to run.
//===========================================
#ifndef _LUMINA_TERMINAL_TAB_PAGE_H
#define _LUMINA_TERMINAL_TAB_PAGE_H

#include <QAction>
#include <QList>
#include <QSplitter>
#include <QString>
#include <QWidget>

#include "LayoutModel.h"
#include "Settings.h"

class TerminalWidget;

class TabPage : public QWidget{
	Q_OBJECT
public:
	//This constructor creates the page with one terminal. The terminal starts the shell in "directory".
	//windowNumber is the number of the window for which the program creates the page.
	//The names of the history files use this number.
	TabPage(Settings *settings, const QString &directory, QWidget *parent = nullptr, int windowNumber = 1);
	//This constructor creates the page from a saved layout.
	//The page has the same split views, and each terminal starts in its saved directory.
	TabPage(Settings *settings, const SplitNode &layout, QWidget *parent = nullptr, int windowNumber = 1);
	~TabPage();

	//This function returns the number of this tab.
	//The count includes all the tabs that the program created after its start.
	int tabNumber() const;
	//This function returns the name of the history files of a terminal without the file extension.
	//If the program does not save the history, the result is empty.
	QString historyBaseName(TerminalWidget *terminal) const;

	//This function returns the split views and the directory of each terminal.
	//The program saves this data.
	SplitNode exportLayout() const;

	QList<TerminalWidget*> terminals() const;
	//This function returns the terminal that has the keyboard focus, or that had it last.
	TerminalWidget* currentTerminal() const;

	//This function splits the current terminal.
	//If the orientation is Qt::Horizontal, the new terminal is on the right side.
	//If the orientation is Qt::Vertical, the new terminal is below.
	//The new terminal starts in the directory of the current terminal.
	TerminalWidget* split(Qt::Orientation orientation);
	void closeTerminal(TerminalWidget *terminal);
	void closeCurrentTerminal();

	//This function moves the keyboard focus to the terminal adjacent to the current terminal.
	//The values of horizontal and vertical are -1, 0 or 1 (for example, -1 and 0 for the left side).
	void focusNeighbor(int horizontal, int vertical);

	//This function reads the settings again and applies them to each terminal.
	void applySettings();
	//This function sets the actions for the right click menu of each terminal on this page.
	void setContextMenuActions(const QList<QAction*> &actions);

	QString title() const;   //The title of the current terminal.
	bool hasRootTerminal() const;
	bool isBusy() const;     //A program runs in one terminal or more.

signals:
	void titleChanged();
	void sessionChanged();          //The host, the user, the directory or the root state of a terminal changed.
	void currentTerminalChanged();
	void layoutChanged();           //The page added or removed a split, or the size of a split changed.
	void finished();                //The last terminal closed.

private slots:
	void terminalFocused();
	void terminalFinished();

private:
	Settings *settings;
	QSplitter *rootSplitter;
	TerminalWidget *current;
	QList<QAction*> contextMenuActions;
	int windowNumberValue;
	int tabNumberValue;
	int nextPaneNumber;

	//This function starts or stops the history logger of a terminal.
	//The settings tell the function which of the two to do.
	void updateHistoryLogger(TerminalWidget *terminal);
	//This function puts a mark on the current terminal when the page shows more than one terminal.
	void updateActiveIndicators();
	void setup();
	void makeCurrent(TerminalWidget *terminal);
	TerminalWidget* createTerminal(const QString &directory, const QString &sshCommand = QString());
	//This function creates the terminal of a saved layout.
	//If the saved directory does not exist, the shell starts in the home directory.
	//Then the function writes a "cd" command to the saved directory on the command line.
	//The page keeps the saved directory until the shell goes to a different directory.
	TerminalWidget* restoreTerminal(const SplitNode &node);
	QSplitter* createSplitter(Qt::Orientation orientation);
	void buildChildren(QSplitter *splitter, const SplitNode &node);
	SplitNode exportNode(QWidget *widget) const;
	static void shareSpaceEqually(QSplitter *splitter);
};

#endif
