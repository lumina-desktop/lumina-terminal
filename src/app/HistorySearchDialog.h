//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This is a window where the user finds text in the saved history files (~/.lterm).
//===========================================
#ifndef _LUMINA_TERMINAL_HISTORY_SEARCH_DIALOG_H
#define _LUMINA_TERMINAL_HISTORY_SEARCH_DIALOG_H

#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QTreeWidget>

#include "Settings.h"

class HistorySearchDialog : public QDialog{
	Q_OBJECT
public:
	HistorySearchDialog(Settings *settings, const QString &text, QWidget *parent = nullptr);

	int resultCount() const;

public slots:
	void search();

private slots:
	void copyCurrentLine();

private:
	Settings *settings;
	QLineEdit *textEdit;
	QTreeWidget *results;
	QLabel *statusLabel;
};

#endif
