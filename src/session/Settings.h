//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This class holds the saved options of the program.
//  Each option has one typed function.
//  The class stores the options in the settings file lumina-desktop/lumina-terminal.
//  The signal changed() tells each window that an option has a new value.
//===========================================
#ifndef _LUMINA_TERMINAL_SETTINGS_H
#define _LUMINA_TERMINAL_SETTINGS_H

#include <QColor>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariant>

class Settings : public QObject{
	Q_OBJECT
public:
	//This constructor uses the settings file of the user.
	Settings(QObject *parent = nullptr);
	//This constructor uses a settings file at the given path. The tests use it.
	Settings(const QString &filePath, QObject *parent = nullptr);

	// --- The font. If the family is empty or the size is 0, the program uses the fixed-width font of the system. ---
	QString fontFamily() const;
	void setFontFamily(const QString &family);
	int fontSize() const;
	void setFontSize(int points);

	// --- The number of lines that the terminal keeps above the screen. ---
	int scrollbackLines() const;
	void setScrollbackLines(int lines);

	// --- The transparent background. The opacity is from 0.1 (almost not visible) to 1.0 (opaque). ---
	bool opacityEnabled() const;
	void setOpacityEnabled(bool enabled);
	double opacity() const;
	void setOpacity(double value);

	// --- The red mark for root and the colors for the names of remote hosts. ---
	bool identityColors() const;
	void setIdentityColors(bool enabled);

	// --- If this option is on, bash and zsh load the shell integration script. ---
	bool shellIntegration() const;
	void setShellIntegration(bool enabled);

	// --- The clock at the top right of each window. The format is the same as for QTime::toString(). ---
	bool showClock() const;
	void setShowClock(bool show);
	QString clockFormat() const;
	void setClockFormat(const QString &format);

	// --- If this option is on, the program asks the user before it closes a window or a tab in which a program is in operation. ---
	bool confirmClose() const;
	void setConfirmClose(bool confirm);

	// --- If this option is on, the program opens the windows, tabs and split views of the last session again at the start. ---
	bool restoreSession() const;
	void setRestoreSession(bool restore);

	// --- The saved ssh targets, for example "admin@server" or "-p 2222 admin@server". ---
	QStringList sshTargets() const;
	void setSshTargets(const QStringList &targets);

	// --- If this option is on, the tab shows the git branch of the current directory. ---
	bool showGitBranch() const;
	void setShowGitBranch(bool show);
	//If this option is on, the prompt of a local bash shows the git branch after the directory.
	bool gitBranchInPrompt() const;
	void setGitBranchInPrompt(bool show);

	// --- If this option is on, the program saves all the output of the terminals and the commands in files. ---
	bool historyEnabled() const;
	void setHistoryEnabled(bool enabled);
	QString historyDirectory() const;   //The default is ~/.lterm.
	void setHistoryDirectory(const QString &directory);

	// --- If this option is on, the cursor blinks. ---
	bool cursorBlink() const;
	void setCursorBlink(bool blink);

	// --- The colors. If a color is not valid, the program uses the built-in color. ---
	QColor paletteColor(int index) const;   //The index is from 0 to 15.
	void setPaletteColor(int index, const QColor &color);
	QColor rootColor() const;
	void setRootColor(const QColor &color);

signals:
	void changed(QString key);

private:
	QSettings *store;

	QVariant value(const QString &key, const QVariant &fallback) const;
	void setValue(const QString &key, const QVariant &newValue);
};

#endif
