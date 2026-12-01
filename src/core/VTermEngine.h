//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This class is the terminal emulation. It contains one libvterm
//  instance and the scrollback.
//  It changes the output of a program into a grid of cells.
//  It changes key actions and mouse actions into the bytes that the
//  program expects.
//  This header does not use libvterm types. This is intentional.
//===========================================
//  Line numbers: line 0 is the oldest scrollback line. The screen rows
//  come after the scrollback. The formula is line = scrollbackCount() + row.
//===========================================
#ifndef _LUMINA_TERMINAL_VTERM_ENGINE_H
#define _LUMINA_TERMINAL_VTERM_ENGINE_H

#include <QByteArray>
#include <QObject>
#include <QRgb>
#include <QString>
#include <QVector>

//One character cell with all the data that is necessary to paint it.
struct TerminalCell{
	QString text;            //The text is empty for a blank cell.
	int width = 1;           //1: normal character. 2: wide character. 0: second half of a wide character.
	QRgb foreground = 0;     //The value is valid only when defaultForeground is false.
	QRgb background = 0;     //The value is valid only when defaultBackground is false.
	bool defaultForeground = true;
	bool defaultBackground = true;
	bool bold = false;
	bool italic = false;
	bool underline = false;
	bool strike = false;
	bool reverse = false;
	bool conceal = false;
};

class VTermEngine : public QObject{
	Q_OBJECT
public:
	enum CursorShape{ BlockCursor, UnderlineCursor, BarCursor };
	enum MouseMode{ MouseNone, MouseClick, MouseDrag, MouseMove };

	VTermEngine(int rows, int columns, int scrollbackLimit, QObject *parent = nullptr);
	~VTermEngine();

	// --- Size ---
	int rows() const;
	int columns() const;
	void resize(int rows, int columns);

	// --- Scrollback ---
	int scrollbackCount() const;
	int lineCount() const;            //The value is scrollbackCount() + rows().
	qint64 droppedLineCount() const;  //The number of lines that the engine removed from the top because of the limit.
	void setScrollbackLimit(int lines);
	void clearScrollback();
	//This function puts the emulator back into its start state. The start state has an empty screen, default modes and default colors.
	void reset();

	// --- Colors ---
	//This function sets one of the 16 named colors (index 0-15). Programs select these colors by number.
	void setPaletteColor(int index, QRgb color);

	// --- Content ---
	TerminalCell cell(int line, int column) const;
	//The text of one line between two columns (the two columns included), without the spaces at the end.
	QString lineText(int line, int firstColumn, int lastColumn) const;
	QString lineText(int line) const;
	//The same range, but the function keeps the spaces at the end.
	QString lineTextWithSpaces(int line, int firstColumn, int lastColumn) const;
	//True when this line is the wrapped rest of the line before it.
	//This occurs when the program printed one long line and the terminal divided it at its right edge.
	bool lineIsContinuation(int line) const;
	//The full line. For each character of the text, the function also gives the column of that character.
	//(The character position and the column are different after wide characters.)
	QString lineText(int line, QVector<int> &columnOfCharacter) const;

	// --- State set by the program ---
	int cursorRow() const;
	int cursorColumn() const;
	bool cursorVisible() const;
	CursorShape cursorShape() const;
	bool alternateScreen() const;     //True when a full screen program (editor, pager) is active.
	MouseMode mouseMode() const;      //The mouse events that the program requested.
	QString title() const;

	// --- Output of the program ---
	void processOutput(const QByteArray &bytes);

	// --- Input for the program. The engine sends the bytes for the program through bytesForProgram() ---
	//This function sends special keys (Enter, arrow keys, function keys and other such keys).
	//It returns false when "key" is not a special key. The caller then sends the text of the key.
	bool sendKey(int key, Qt::KeyboardModifiers modifiers);
	void startPaste();
	void endPaste();
	void sendMouseMove(int row, int column, Qt::KeyboardModifiers modifiers);
	//The values of "button" are:
	//- 1: left
	//- 2: middle
	//- 3: right
	//- 4: wheel up
	//- 5: wheel down
	void sendMouseButton(int button, bool pressed, Qt::KeyboardModifiers modifiers);
	void setFocus(bool focused);

signals:
	void bytesForProgram(QByteArray bytes);
	//The screen rows that the widget must paint again. contentScrolled is true when lines moved into the scrollback.
	void rowsDamaged(int firstRow, int lastRow, bool contentScrolled);
	void scrollbackChanged(int pushedLines);
	void cursorMoved();
	void titleChanged(QString title);
	void bell();
	//An operating system command (OSC) that the emulator does not process itself.
	//An example is a report of the shell integration.
	//The engine emits this signal while it processes the output.
	//As a result, the cursor position at that time is the position of the sequence in the text.
	void oscReceived(int command, QByteArray payload);

private:
	struct Private;
	Private *d;
};

#endif
