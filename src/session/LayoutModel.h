//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This file describes all the open items of the session:
//  - the windows
//  - the tabs of each window
//  - the split views in each tab
//  - the directory of each terminal
//  - the command that was in operation in each terminal
//  The description is plain data. The program can write it to JSON and read it from JSON.
//  The windows make the description when the program saves the session.
//  At the next start, the program makes the windows again from the description.
//===========================================
#ifndef _LUMINA_TERMINAL_LAYOUT_MODEL_H
#define _LUMINA_TERMINAL_LAYOUT_MODEL_H

#include <QJsonObject>
#include <QList>
#include <QString>

//One node in the split tree of a tab. A node is a terminal or a split. A split contains more nodes.
struct SplitNode{
	bool isTerminal = true;

	// --- The data of a terminal. ---
	QString directory;   //The directory in which the program starts the shell of the terminal again.
	QString command;     //The command that was in operation (examples: "top", "ssh host"). The text is empty if the shell waited for a command.

	// --- The data of a split. ---
	bool sideBySide = true;    //If true, the children are side by side. If false, one child is above the other.
	QList<int> sizes;          //The part of the space that each child gets.
	QList<SplitNode> children;

	QJsonObject toJson() const;
	static SplitNode fromJson(const QJsonObject &object);
	//This function gives the number of terminals in this node and below it.
	int terminalCount() const;
};

struct TabLayout{
	SplitNode root;
};

struct WindowLayout{
	int width = 0;      //If the value is 0, the size is not known. Then the window uses the normal start size.
	int height = 0;
	int currentTab = 0;
	QList<TabLayout> tabs;
};

struct SessionLayout{
	QList<WindowLayout> windows;

	QJsonObject toJson() const;
	static SessionLayout fromJson(const QJsonObject &object);
	bool isEmpty() const;
};

#endif
