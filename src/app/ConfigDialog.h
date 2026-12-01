//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This is the settings window. It shows the saved options.
//  When the user selects "OK" or "Apply", the window saves the options.
//  Each open terminal then uses the new options immediately.
//  The pages are General, Colors, SSH and History.
//===========================================
#ifndef _LUMINA_TERMINAL_CONFIG_DIALOG_H
#define _LUMINA_TERMINAL_CONFIG_DIALOG_H

#include <QCheckBox>
#include <QColor>
#include <QDialog>
#include <QFontComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTabWidget>

#include "Settings.h"

class ConfigDialog : public QDialog{
	Q_OBJECT
public:
	enum Page{ GeneralPage, ColorsPage, SshPage, HistoryPage };

	ConfigDialog(Settings *settings, QWidget *parent = nullptr);

	//This function shows the specified page of the dialog.
	void showPage(Page page);

	// --- The list of ssh targets (the tests also use these functions) ---
	void addSshTarget(const QString &target);
	QStringList sshTargets() const;

public slots:
	void apply();

private slots:
	void acceptAndApply();
	void updateEnabledParts();
	void addTypedSshTarget();
	void removeSelectedSshTarget();
	void chooseColor();
	void resetColors();
	void chooseHistoryDirectory();

private:
	Settings *settings;
	QTabWidget *pages;

	//The widgets of the General page.
	QCheckBox *systemFontBox;
	QFontComboBox *fontFamilyBox;
	QSpinBox *fontSizeBox;
	QSpinBox *scrollbackBox;
	QCheckBox *opacityBox;
	QSlider *opacitySlider;
	QLabel *opacityLabel;
	QCheckBox *identityBox;
	QCheckBox *gitBranchBox;
	QCheckBox *gitPromptBox;
	QCheckBox *cursorBlinkBox;
	QCheckBox *integrationBox;
	QCheckBox *clockBox;
	QLineEdit *clockFormatEdit;
	QCheckBox *confirmCloseBox;
	QCheckBox *restoreSessionBox;

	//The widgets of the Colors page. There are 16 terminal colors and the root color.
	//An invalid color means that the terminal uses the built-in color.
	QPushButton *colorButtons[17];
	QColor chosenColors[17];

	//The widgets of the SSH page.
	QListWidget *sshList;
	QLineEdit *sshEdit;

	//The widgets of the History page.
	QCheckBox *historyBox;
	QLineEdit *historyDirectoryEdit;
	QLabel *historySizeLabel;

	QWidget* createGeneralPage();
	QWidget* createColorsPage();
	QWidget* createSshPage();
	QWidget* createHistoryPage();
	void load();
	void showColor(int index);
};

#endif
