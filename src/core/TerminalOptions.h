//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This file contains the options of one terminal widget.
//  The core library does not read settings files.
//  The host program fills this structure from its own settings and gives it to the widget.
//===========================================
#ifndef _LUMINA_TERMINAL_OPTIONS_H
#define _LUMINA_TERMINAL_OPTIONS_H

#include <QColor>
#include <QFont>
#include <QFontDatabase>
#include <QPalette>
#include <QString>

struct TerminalOptions{
	QFont font;                 //The font of the terminal. It has a fixed width.
	QColor foreground;          //The default color of the text.
	QColor background;          //The default color of the background.
	QColor selectionForeground;
	QColor selectionBackground;
	QColor palette[16];         //The 16 named colors that programs use. Colors 0-7 are normal and colors 8-15 are bright.
	//Identity colors apply to a prompt "user@host ... #".
	//- The name of a remote host gets a color that the widget calculates from the name.
	//- For root, the user name and the "#" get rootColor.
	//- A terminal that is root also gets a frame in rootColor.
	bool identityColors;
	QColor rootColor;
	//This option puts the git branch in the prompt.
	//A local bash with shell integration adds " (branch)" after the directory of its prompt.
	//When identityColors is on, the name gets a color that the widget calculates from the name.
	//The option has an effect only on shells that start after the change.
	bool gitBranchInPrompt;
	bool cursorBlink;           //When this option is on, the cursor blinks in the terminal that has the keyboard focus.
	qreal opacity;             //The opacity of the background. The value 1.0 is opaque. The host window must have transparency support.
	int scrollbackLines;        //The number of lines that the terminal keeps above the screen.
	QString shellProgram;       //The shell program. If the value is empty, the terminal uses the login shell of the user.
	QString termName;           //The value of the TERM variable for the program.
	//The directory that contains the shell integration scripts.
	//When the value is set, a local bash or zsh loads its script at start.
	//The files of the user do not change.
	//If the value is empty, the shell loads nothing automatically.
	QString shellIntegrationDirectory;

	//The defaults are:
	//- the fixed-width font of the system
	//- the colors from the theme palette
	//- 1000 lines of scrollback
	//- an opaque background
	static TerminalOptions defaults(const QPalette &palette){
	  TerminalOptions options;
	  options.font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
	  options.foreground = palette.color(QPalette::Active, QPalette::Text);
	  options.background = palette.color(QPalette::Active, QPalette::Base);
	  options.selectionForeground = palette.color(QPalette::Active, QPalette::HighlightedText);
	  options.selectionBackground = palette.color(QPalette::Active, QPalette::Highlight);
	  //The sequence is black, red, green, yellow, blue, magenta, cyan, white. The bright colors follow.
	  //There are two tables so that the user can read the colors on the background of the theme.
	  //The bright colors are for a dark background. The dark colors are for a light background.
	  static const char *colorsOnDark[16] = {
	    "#232627", "#ed1515", "#11d116", "#f67400", "#1d99f3", "#9b59b6", "#1abc9c", "#fcfcfc",
	    "#7f8c8d", "#c0392b", "#1cdc9a", "#fdbc4b", "#3daee9", "#8e44ad", "#16a085", "#ffffff"
	  };
	  static const char *colorsOnLight[16] = {
	    "#2e3436", "#cc0000", "#4e9a06", "#c4a000", "#3465a4", "#75507b", "#06989a", "#7c8082",
	    "#555753", "#ef2929", "#3c8a0f", "#b58900", "#2a7ae2", "#a347ba", "#0b9fa1", "#8e9294"
	  };
	  bool darkBackground = (options.background.lightness() < 128);
	  for(int index = 0; index < 16; index++){
	    options.palette[index] = QColor(darkBackground ? colorsOnDark[index] : colorsOnLight[index]);
	  }
	  options.identityColors = true;
	  options.rootColor = QColor("#ed1515");
	  options.gitBranchInPrompt = false;
	  options.cursorBlink = false;
	  options.opacity = 1.0;
	  options.scrollbackLines = 1000;
	  options.termName = "xterm-256color";
	  return options;
	}
};

#endif
