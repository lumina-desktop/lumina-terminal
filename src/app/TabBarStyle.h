//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This is the style that draws the tab row. It draws all items the same as
//  the normal style, with one exception. The exception is a git branch
//  at the end of a tab text ("title [branch]").
//  The style calculates a color from the name of the branch and draws the
//  name in that color. The terminal uses the same color for that branch
//  in the prompt.
//===========================================
#ifndef _LUMINA_TERMINAL_TAB_BAR_STYLE_H
#define _LUMINA_TERMINAL_TAB_BAR_STYLE_H

#include <QColor>
#include <QProxyStyle>

class TabBarStyle : public QProxyStyle{
public:
	TabBarStyle();

	//If "colored" is false, the style draws each tab text in one color.
	void setBranchColored(bool colored);
	bool branchColored() const;

	//This function gives the color of a branch name for a dark background or for a light background.
	static QColor branchColor(const QString &branch, bool darkBackground);

	void drawItemText(QPainter *painter, const QRect &rectangle, int flags, const QPalette &palette,
	    bool enabled, const QString &text, QPalette::ColorRole textRole = QPalette::NoRole) const override;

private:
	bool colored;
};

#endif
