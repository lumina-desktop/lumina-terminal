//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "TabBarStyle.h"

#include <QFontMetrics>
#include <QPainter>
#include <QRegularExpression>

#include "SessionInfo.h"

TabBarStyle::TabBarStyle() : QProxyStyle(){
  colored = false;
}

void TabBarStyle::setBranchColored(bool newColored){
  colored = newColored;
}

bool TabBarStyle::branchColored() const{
  return colored;
}

QColor TabBarStyle::branchColor(const QString &branch, bool darkBackground){
  //This is the same rule that the program uses for host names and for the branch in the prompt.
  return QColor::fromHsl(SessionInfo::hostHue(branch), 200, darkBackground ? 160 : 90);
}

void TabBarStyle::drawItemText(QPainter *painter, const QRect &rectangle, int flags, const QPalette &palette,
    bool enabled, const QString &text, QPalette::ColorRole textRole) const{
  //The pattern finds a tab text that has " [branch]" at its end.
  static const QRegularExpression pattern(" \\[([^\\[\\]]+)\\]$");
  QRegularExpressionMatch match = pattern.match(text);
  //Qt draws a "&" as an underline, and this changes the widths.
  //If the text contains a "&", let the normal style draw it.
  if(!colored || !match.hasMatch() || text.contains('&')){
    QProxyStyle::drawItemText(painter, rectangle, flags, palette, enabled, text, textRole);
    return;
  }
  QString branch = match.captured(1);
  QString before = text.left(match.capturedStart(1)); //The text from the start to the "[". The "[" is included.
  QFontMetrics metrics = painter->fontMetrics();
  //This is the area that the full text uses. The style draws the three parts in this area from left to right.
  QRect whole = QProxyStyle::itemTextRect(metrics, rectangle, flags, enabled, text);
  int partFlags = (flags & ~Qt::AlignHorizontal_Mask) | Qt::AlignLeft;
  QRect part = whole;
  part.setRight(rectangle.right() + 8); //The extra space is for rounding errors. As a result, Qt does not cut or shorten a part.

  QProxyStyle::drawItemText(painter, part, partFlags, palette, enabled, before, textRole);

  part.setLeft(whole.left() + metrics.horizontalAdvance(before));
  bool darkBackground = (palette.color(QPalette::Window).lightness() < 128);
  QColor color = branchColor(branch, darkBackground);
  QPalette branchPalette = palette;
  if(textRole != QPalette::NoRole){ branchPalette.setColor(textRole, color); }
  painter->save();
  painter->setPen(color);
  QProxyStyle::drawItemText(painter, part, partFlags, branchPalette, enabled, branch, textRole);
  painter->restore();

  part.setLeft(part.left() + metrics.horizontalAdvance(branch));
  QProxyStyle::drawItemText(painter, part, partFlags, palette, enabled, "]", textRole);
}
