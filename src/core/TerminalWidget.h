//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This file contains one terminal. The terminal is a plain widget that runs a program on a PTY.
//  The widget shows the output of the program and sends the keyboard and mouse input to it.
//  A host program can put the widget in any window or layout.
//  Examples are a terminal window and a file manager pane.
//===========================================
#ifndef _LUMINA_TERMINAL_WIDGET_H
#define _LUMINA_TERMINAL_WIDGET_H

#include <QAction>
#include <QClipboard>
#include <QElapsedTimer>
#include <QList>
#include <QFont>
#include <QProcessEnvironment>
#include <QScrollBar>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include "TerminalOptions.h"
#include "VTermEngine.h"

class Pty;
class SessionInfo;

class TerminalWidget : public QWidget{
	Q_OBJECT
public:
	TerminalWidget(QWidget *parent = nullptr);
	TerminalWidget(const TerminalOptions &options, QWidget *parent = nullptr);
	~TerminalWidget();

	TerminalOptions terminalOptions() const;
	void setTerminalOptions(const TerminalOptions &options);

	//Start the shell of the user in "directory".
	//If the directory does not exist, the shell starts in the home directory.
	bool startShell(const QString &directory);
	//Start a program (absolute path) as an alternative to the shell.
	bool startProgram(const QString &program, const QStringList &arguments, const QString &directory);

	//Send bytes to the program as if the user typed them.
	void writeInput(const QByteArray &bytes);
	//Set the text that the terminal types for the user one time.
	//The terminal types the text when the shell shows its first prompt after its start.
	//If the text has no line end, it stays on the command line. Then the user can run it or edit it.
	void setInitialInput(const QByteArray &bytes);

	//The result is true when the shell itself owns the terminal.
	//Then the shell waits at its prompt and no command runs.
	bool isIdle() const;

	//The host, user, directory, root state and remote state of this terminal.
	SessionInfo *sessionInfo() const;
	//The directory of the shell.
	//The value is empty when the directory is not known (remote host without shell integration).
	QString currentDirectory() const;
	//The screen row where the shell started its current prompt.
	//Shell integration (OSC 133) reports this row.
	//The value is -1 when the row is not known or is not on the screen.
	int promptRow() const;
	//Read the session information from the system immediately. Do not wait for the next output.
	void refreshSessionInfo();

	//Set the actions of the host program. The right click menu shows them below Copy and Paste.
	void setContextMenuActions(const QList<QAction*> &actions);

	//Search the scrollback and the screen.
	//- The first call for a text starts at the bottom (backward) or at the top.
	//- Each subsequent call continues from the last match.
	//- When the search finds no more matches, it starts again at the opposite end.
	//The widget selects a match and scrolls it into view.
	//The function returns false when the text does not occur.
	bool findText(const QString &text, bool backward, bool caseSensitive);

	//Show or hide a bar at the top of the terminal.
	//The bar identifies the active terminal when a split view contains more than one terminal.
	void setActiveIndicator(bool shown);

	QString title() const;
	//The text that is on the screen at this time, with one line for each row.
	QString screenText() const;
	bool hasSelection() const;
	QString selectedText() const;

	QSize sizeHint() const override;

public slots:
	void copySelection();
	void paste();          //Paste from the clipboard.
	void pasteSelection(); //Paste from the mouse selection.
	void scrollToBottom();
	//Empty the scrollback and the screen and set the emulator to its start state.
	//If a shell waits at its prompt, the widget tells it to print the prompt again.
	void clearScrollbackAndReset();

signals:
	void focused(); //This terminal received the keyboard focus.
	void finished(int exitCode);  //The program stopped.
	void titleChanged(QString title);
	void bell();
	void sessionInfoChanged(); //A value of sessionInfo() changed.
	//All the bytes that the program prints, at the time of their arrival.
	//The history log uses this signal.
	void outputReceived(QByteArray bytes);
	//The user entered a command at a shell prompt. The widget reads the text from the screen.
	//As a result, input that the screen does not show (a password) does not occur here.
	void commandEntered(QString command);

protected:
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	void keyPressEvent(QKeyEvent *event) override;
	void inputMethodEvent(QInputMethodEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void mouseReleaseEvent(QMouseEvent *event) override;
	void mouseDoubleClickEvent(QMouseEvent *event) override;
	void wheelEvent(QWheelEvent *event) override;
	void contextMenuEvent(QContextMenuEvent *event) override;
	void focusInEvent(QFocusEvent *event) override;
	void focusOutEvent(QFocusEvent *event) override;
	bool focusNextPrevChild(bool next) override;

private slots:
	void programOutput(QByteArray bytes);
	void rowsDamaged(int firstRow, int lastRow, bool contentScrolled);
	void scrollbackChanged(int pushedLines);
	void cursorMoved();
	void scrollBarMoved(int value);
	void oscReceived(int command, QByteArray payload);
	void titleReceived(QString title);
	void sessionChanged();
	void autoScrollSelection();
	void blinkCursor();

private:
	//A position in the text. The value of "line" stays the same when the scrollback
	//drops old lines. The formula is: line = engine line + dropped line count.
	struct TextPosition{
		qint64 line = 0;
		int column = 0;
	};
	TextPosition cursorPosition() const;

	TerminalOptions options;
	VTermEngine *engine;
	Pty *pty;
	QScrollBar *scrollBar;
	SessionInfo *session;
	QTimer *sessionTimer; //This timer reads the session information a short time after the output stops.

	//The prompt marks from shell integration (OSC 133).
	bool promptKnown;
	TextPosition promptStart; //The position where the shell started to print its prompt.
	TextPosition inputStart;  //The position where the prompt ends and the typed command starts.

	//The font measurements.
	QFont fonts[4]; //The fonts are normal, bold, italic, and bold with italic.
	int cellWidth;
	int cellHeight;
	int fontAscent;
	int margin; //The space between the widget border and the text.

	int scrollOffset;     //The number of lines that the view is above the bottom. With the value 0, the widget shows the screen.
	int wheelRemainder;   //The wheel movement that is not yet changed into lines.
	int lastCursorRow;

	//The selection.
	bool selectionActive;
	bool selecting; //The user holds the left button down.
	TextPosition selectionAnchor;
	TextPosition selectionEnd;
	QElapsedTimer doubleClickTimer;

	QList<QAction*> contextMenuActions;
	QByteArray initialInput;

	//The find function.
	QString lastFindText;
	bool findHasMatch;
	qint64 findLine;   //The line of the last match (stable position).
	int findIndex;     //The character position of the last match in the text of that line.

	bool activeIndicator;
	QTimer *autoScrollTimer;  //This timer scrolls when the user drags a selection past the top or bottom edge.
	QPoint lastDragPoint;
	QTimer *blinkTimer;
	bool cursorBlinkOn;       //The value is true in the visible half of the blink.

	//This function gives the text between two positions.
	//A long line that the terminal wrapped stays one line. Each other line ends with a line break.
	QString textBetween(const TextPosition &first, const TextPosition &last) const;
	void selectMatch(int engineLine, int firstColumn, int lastColumn);
	void updateBlinkTimer();

	QVector<TerminalCell> rowCells;   //The widget uses this buffer again for each row that it paints.
	QVector<QRgb> rowForeground;
	QVector<QRgb> rowIdentity;        //The identity color for each column. The value is 0 where there is no identity color.

	//This function fills rowIdentity for the row that is in rowCells.
	void findIdentityColors(int columns);
	QColor hostColor(const QString &host) const;

	void setup();
	QProcessEnvironment programEnvironment() const;
	void applyFont();
	void applyPalette();
	void updateGridSize();
	void clearPromptBeforeResize(int newColumns);
	void updateScrollBar();
	void scrollLines(int lines); //A positive value scrolls to the older lines.
	void updateRows(int firstRow, int lastRow);
	void paintRow(QPainter &painter, int row);

	int firstVisibleLine() const;
	TextPosition positionAt(const QPoint &point) const;
	int rowAt(const QPoint &point) const;
	int columnAt(const QPoint &point) const;
	void selectionRange(TextPosition &first, TextPosition &last) const;
	bool isSelected(qint64 line, int column) const;
	void clearSelection();
	void selectWordAt(const TextPosition &position);
	void selectLineAt(const TextPosition &position);
	void copySelectionToMouseClipboard();

	bool mouseGoesToProgram(Qt::KeyboardModifiers modifiers) const;
	static int mouseButtonNumber(Qt::MouseButton button);
	void pasteFrom(QClipboard::Mode mode);
	QByteArray bytesForKey(QKeyEvent *event) const;
};

#endif
