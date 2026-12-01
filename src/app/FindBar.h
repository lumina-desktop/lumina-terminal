//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This is the bar at the bottom of a window. The user uses it to find
//  text in the current terminal. The bar only sends a request for a search.
//  The window does the search in the terminal.
//===========================================
#ifndef _LUMINA_TERMINAL_FIND_BAR_H
#define _LUMINA_TERMINAL_FIND_BAR_H

#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QWidget>

class FindBar : public QWidget{
	Q_OBJECT
public:
	FindBar(QWidget *parent = nullptr);

	//This function shows the bar and gives the keyboard focus to its text field.
	void activate();
	//This function tells the user if the last search found a match.
	void showResult(bool found);
	QString text() const;

signals:
	//If "backward" is true, the search goes up, in the direction of the older text.
	void findRequested(QString text, bool backward, bool caseSensitive);
	//This signal is a request to find this text in the saved history files.
	void historySearchRequested(QString text);
	void closed();

protected:
	void keyPressEvent(QKeyEvent *event) override;

private slots:
	void textEdited();
	void findPrevious();
	void findNext();
	void closeBar();

private:
	QLineEdit *textEdit;
	QCheckBox *caseBox;
	QLabel *resultLabel;
};

#endif
