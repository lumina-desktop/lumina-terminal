//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include <QtTest>

#include "VTermEngine.h"

class VTermEngineTest : public QObject{
	Q_OBJECT
private slots:
	void textAppearsOnScreen();
	void cursorFollowsText();
	void colorsAndAttributes();
	void paletteColorsAreUsed();
	void wideCharacterUsesTwoCells();
	void linesMoveIntoScrollback();
	void scrollbackLimitIsKept();
	void resizeChangesSize();
	void titleIsReported();
	void alternateScreenIsReported();
	void mouseModeIsReported();
	void specialKeysProduceBytes();
	void textKeysAreNotSpecial();
	void pasteMarkersOnlyWhenRequested();
	void damageIsReported();
	void unknownOscIsPassedOn();
	void cursorFollowsResize();
	void wrappedLinesAreKnown();
};

void VTermEngineTest::wrappedLinesAreKnown(){
  VTermEngine engine(4, 10, 100);
  //The output is one line of 25 characters on a screen of 10 columns, then a short line.
  engine.processOutput("aaaaaaaaaabbbbbbbbbbccccc\r\nshort\r\n");
  QCOMPARE(engine.lineText(0), QString("aaaaaaaaaa"));
  QCOMPARE(engine.lineText(1), QString("bbbbbbbbbb"));
  QCOMPARE(engine.lineText(2), QString("ccccc"));
  QVERIFY(!engine.lineIsContinuation(0));
  QVERIFY(engine.lineIsContinuation(1));
  QVERIFY(engine.lineIsContinuation(2));
  QVERIFY(!engine.lineIsContinuation(3)); //The text "short" is a separate line.

  //The result is the same after the lines moved into the scrollback.
  engine.processOutput("x\r\ny\r\nz\r\nlast");
  QVERIFY(engine.scrollbackCount() >= 4);
  QCOMPARE(engine.lineText(0), QString("aaaaaaaaaa"));
  QVERIFY(!engine.lineIsContinuation(0));
  QVERIFY(engine.lineIsContinuation(1));
  QVERIFY(engine.lineIsContinuation(2));
  QCOMPARE(engine.lineText(3), QString("short"));
  QVERIFY(!engine.lineIsContinuation(3));
  QVERIFY(!engine.lineIsContinuation(4));

  //The caller can request the spaces at the right edge.
  VTermEngine spaces(3, 10, 100);
  spaces.processOutput("word word word");
  QCOMPARE(spaces.lineText(0, 0, 9), QString("word word"));
  QCOMPARE(spaces.lineTextWithSpaces(0, 0, 9), QString("word word "));
}

void VTermEngineTest::cursorFollowsResize(){
  VTermEngine engine(6, 20, 100);
  engine.processOutput("one\r\ntwo\r\nthree\r\nfour\r\nprompt$ ");
  QCOMPARE(engine.cursorRow(), 4);
  QCOMPARE(engine.cursorColumn(), 8);
  //The screen becomes shorter (a split view). Lines move up into the scrollback.
  //The cursor must stay on the line with the prompt.
  engine.resize(3, 20);
  QCOMPARE(engine.lineText(engine.scrollbackCount() + engine.cursorRow()), QString("prompt$"));
  QCOMPARE(engine.cursorColumn(), 8);
  //The screen becomes taller again.
  engine.resize(6, 20);
  QCOMPARE(engine.lineText(engine.scrollbackCount() + engine.cursorRow()), QString("prompt$"));
  //The screen becomes narrower than the text. The engine wraps the line. The cursor follows the end of the line.
  engine.resize(6, 5);
  QCOMPARE(engine.lineText(engine.scrollbackCount() + engine.cursorRow()), QString("t$"));
}

void VTermEngineTest::unknownOscIsPassedOn(){
  VTermEngine engine(5, 20, 100);
  QSignalSpy spy(&engine, &VTermEngine::oscReceived);
  //The bell character ends the first sequence and the third sequence.
  //The string terminator of two characters ends the second sequence.
  engine.processOutput("\x1b]1337;RemoteHost=joe@zeus\x07");
  engine.processOutput("ab\x1b]133;A\x1b\\");
  engine.processOutput("\x1b]7;file://zeus/home/joe\x07");
  QCOMPARE(spy.count(), 3);
  QCOMPARE(spy.at(0).at(0).toInt(), 1337);
  QCOMPARE(spy.at(0).at(1).toByteArray(), QByteArray("RemoteHost=joe@zeus"));
  QCOMPARE(spy.at(1).at(0).toInt(), 133);
  QCOMPARE(spy.at(1).at(1).toByteArray(), QByteArray("A"));
  QCOMPARE(spy.at(2).at(0).toInt(), 7);
  QCOMPARE(spy.at(2).at(1).toByteArray(), QByteArray("file://zeus/home/joe"));
  //The sequences leave no text on the screen.
  QCOMPARE(engine.lineText(0), QString("ab"));
  //The emulator itself uses the title sequence. The engine does not emit oscReceived for this sequence.
  engine.processOutput("\x1b]0;title\x07");
  QCOMPARE(spy.count(), 3);
}

void VTermEngineTest::textAppearsOnScreen(){
  VTermEngine engine(5, 20, 100);
  engine.processOutput("hello\r\nworld");
  QCOMPARE(engine.lineText(0), QString("hello"));
  QCOMPARE(engine.lineText(1), QString("world"));
  QCOMPARE(engine.lineText(1, 1, 3), QString("orl"));
}

void VTermEngineTest::cursorFollowsText(){
  VTermEngine engine(5, 20, 100);
  QSignalSpy spy(&engine, &VTermEngine::cursorMoved);
  engine.processOutput("abc\r\nde");
  QCOMPARE(engine.cursorRow(), 1);
  QCOMPARE(engine.cursorColumn(), 2);
  QVERIFY(spy.count() > 0);
  QVERIFY(engine.cursorVisible());
  engine.processOutput("\x1b[?25l");
  QVERIFY(!engine.cursorVisible());
}

void VTermEngineTest::colorsAndAttributes(){
  VTermEngine engine(5, 20, 100);
  engine.processOutput("a\x1b[1;4;38;2;10;20;30;48;2;40;50;60mb\x1b[0mc");
  TerminalCell plain = engine.cell(0, 0);
  QVERIFY(plain.defaultForeground);
  QVERIFY(plain.defaultBackground);
  QVERIFY(!plain.bold);
  TerminalCell styled = engine.cell(0, 1);
  QCOMPARE(styled.text, QString("b"));
  QVERIFY(styled.bold);
  QVERIFY(styled.underline);
  QVERIFY(!styled.defaultForeground);
  QCOMPARE(styled.foreground, qRgb(10, 20, 30));
  QCOMPARE(styled.background, qRgb(40, 50, 60));
  QVERIFY(engine.cell(0, 2).defaultForeground);
}

void VTermEngineTest::paletteColorsAreUsed(){
  VTermEngine engine(5, 20, 100);
  engine.setPaletteColor(4, qRgb(1, 2, 3));
  engine.processOutput("\x1b[34mb");
  QCOMPARE(engine.cell(0, 0).foreground, qRgb(1, 2, 3));
  //A changed color also applies to text that is already on the screen.
  engine.setPaletteColor(4, qRgb(7, 8, 9));
  QCOMPARE(engine.cell(0, 0).foreground, qRgb(7, 8, 9));
  //The "reset" command of a program must not restore the built-in colors.
  engine.processOutput("\x1b" "c" "\x1b[34mb");
  QCOMPARE(engine.cell(0, 0).foreground, qRgb(7, 8, 9));
}

void VTermEngineTest::wideCharacterUsesTwoCells(){
  VTermEngine engine(5, 20, 100);
  engine.processOutput(QString::fromUtf8("\xe6\x97\xa5x").toUtf8()); //The output is a wide character, then "x".
  QCOMPARE(engine.cell(0, 0).width, 2);
  QCOMPARE(engine.cell(0, 1).width, 0);
  QCOMPARE(engine.cell(0, 2).text, QString("x"));
  QCOMPARE(engine.lineText(0).length(), 2);
}

void VTermEngineTest::linesMoveIntoScrollback(){
  VTermEngine engine(3, 20, 100);
  QSignalSpy spy(&engine, &VTermEngine::scrollbackChanged);
  engine.processOutput("one\r\ntwo\r\nthree\r\nfour\r\nfive");
  QCOMPARE(engine.scrollbackCount(), 2);
  QCOMPARE(engine.lineCount(), 5);
  QCOMPARE(engine.lineText(0), QString("one"));
  QCOMPARE(engine.lineText(1), QString("two"));
  QCOMPARE(engine.lineText(2), QString("three"));
  QCOMPARE(engine.lineText(4), QString("five"));
  QVERIFY(spy.count() > 0);
  engine.clearScrollback();
  QCOMPARE(engine.scrollbackCount(), 0);
  QCOMPARE(engine.lineText(0), QString("three"));
}

void VTermEngineTest::scrollbackLimitIsKept(){
  VTermEngine engine(2, 20, 10);
  for(int number = 0; number < 50; number++){
    engine.processOutput(QString("line%1\r\n").arg(number).toUtf8());
  }
  QCOMPARE(engine.scrollbackCount(), 10);
  QCOMPARE(engine.droppedLineCount(), qint64(39)); //49 lines moved off the screen. The engine keeps 10 of these lines.
  QCOMPARE(engine.lineText(0), QString("line39"));
  engine.setScrollbackLimit(4);
  QCOMPARE(engine.scrollbackCount(), 4);
  QCOMPARE(engine.lineText(0), QString("line45"));
}

void VTermEngineTest::resizeChangesSize(){
  VTermEngine engine(5, 20, 100);
  engine.processOutput("one\r\ntwo\r\nthree\r\nfour\r\nfive");
  engine.resize(3, 30);
  QCOMPARE(engine.rows(), 3);
  QCOMPARE(engine.columns(), 30);
  //The lines that do not fit on the screen are in the scrollback. The engine loses no lines.
  QCOMPARE(engine.scrollbackCount(), 2);
  QCOMPARE(engine.lineText(0), QString("one"));
  QCOMPARE(engine.lineText(4), QString("five"));
  //When the screen becomes taller, the lines move back from the scrollback to the screen.
  engine.resize(5, 30);
  QCOMPARE(engine.scrollbackCount(), 0);
  QCOMPARE(engine.lineText(0), QString("one"));
}

void VTermEngineTest::titleIsReported(){
  VTermEngine engine(5, 20, 100);
  QSignalSpy spy(&engine, &VTermEngine::titleChanged);
  engine.processOutput("\x1b]0;my title\x07");
  QCOMPARE(spy.count(), 1);
  QCOMPARE(engine.title(), QString("my title"));
}

void VTermEngineTest::alternateScreenIsReported(){
  VTermEngine engine(3, 20, 100);
  engine.processOutput("shell text");
  QVERIFY(!engine.alternateScreen());
  engine.processOutput("\x1b[?1049h");
  QVERIFY(engine.alternateScreen());
  engine.processOutput("editor\r\n\r\n\r\n\r\n\r\n");
  QCOMPARE(engine.scrollbackCount(), 0); //A full screen program adds no lines to the scrollback.
  engine.processOutput("\x1b[?1049l");
  QVERIFY(!engine.alternateScreen());
  QCOMPARE(engine.lineText(0), QString("shell text"));
}

void VTermEngineTest::mouseModeIsReported(){
  VTermEngine engine(5, 20, 100);
  QCOMPARE(engine.mouseMode(), VTermEngine::MouseNone);
  engine.processOutput("\x1b[?1000h");
  QCOMPARE(engine.mouseMode(), VTermEngine::MouseClick);
  QSignalSpy spy(&engine, &VTermEngine::bytesForProgram);
  engine.sendMouseMove(1, 2, Qt::NoModifier);
  engine.sendMouseButton(1, true, Qt::NoModifier);
  QVERIFY(spy.count() > 0);
  engine.processOutput("\x1b[?1000l");
  QCOMPARE(engine.mouseMode(), VTermEngine::MouseNone);
}

void VTermEngineTest::specialKeysProduceBytes(){
  VTermEngine engine(5, 20, 100);
  QSignalSpy spy(&engine, &VTermEngine::bytesForProgram);
  QVERIFY(engine.sendKey(Qt::Key_Return, Qt::NoModifier));
  QCOMPARE(spy.takeFirst().at(0).toByteArray(), QByteArray("\r"));
  QVERIFY(engine.sendKey(Qt::Key_Return, Qt::ShiftModifier));
  QCOMPARE(spy.takeFirst().at(0).toByteArray(), QByteArray("\r"));
  QVERIFY(engine.sendKey(Qt::Key_Backspace, Qt::NoModifier));
  QCOMPARE(spy.takeFirst().at(0).toByteArray(), QByteArray("\x7f"));
  QVERIFY(engine.sendKey(Qt::Key_Backspace, Qt::ControlModifier));
  QCOMPARE(spy.takeFirst().at(0).toByteArray(), QByteArray("\x08"));
  QVERIFY(engine.sendKey(Qt::Key_Up, Qt::NoModifier));
  QCOMPARE(spy.takeFirst().at(0).toByteArray(), QByteArray("\x1b[A"));
  QVERIFY(engine.sendKey(Qt::Key_Backtab, Qt::NoModifier));
  QCOMPARE(spy.takeFirst().at(0).toByteArray(), QByteArray("\x1b[Z"));
  QVERIFY(engine.sendKey(Qt::Key_F5, Qt::NoModifier));
  QCOMPARE(spy.takeFirst().at(0).toByteArray(), QByteArray("\x1b[15~"));
  //The sequence sets the application cursor keys mode. Full screen programs use this mode.
  engine.processOutput("\x1b[?1h");
  QVERIFY(engine.sendKey(Qt::Key_Up, Qt::NoModifier));
  QCOMPARE(spy.takeFirst().at(0).toByteArray(), QByteArray("\x1bOA"));
}

void VTermEngineTest::textKeysAreNotSpecial(){
  VTermEngine engine(5, 20, 100);
  QSignalSpy spy(&engine, &VTermEngine::bytesForProgram);
  QVERIFY(!engine.sendKey(Qt::Key_A, Qt::NoModifier));
  QVERIFY(!engine.sendKey(Qt::Key_Shift, Qt::ShiftModifier));
  QCOMPARE(spy.count(), 0);
}

void VTermEngineTest::pasteMarkersOnlyWhenRequested(){
  VTermEngine engine(5, 20, 100);
  QSignalSpy spy(&engine, &VTermEngine::bytesForProgram);
  engine.startPaste();
  engine.endPaste();
  QCOMPARE(spy.count(), 0);
  engine.processOutput("\x1b[?2004h");
  engine.startPaste();
  engine.endPaste();
  QCOMPARE(spy.count(), 2);
  QCOMPARE(spy.at(0).at(0).toByteArray(), QByteArray("\x1b[200~"));
  QCOMPARE(spy.at(1).at(0).toByteArray(), QByteArray("\x1b[201~"));
}

void VTermEngineTest::damageIsReported(){
  VTermEngine engine(5, 20, 100);
  QSignalSpy spy(&engine, &VTermEngine::rowsDamaged);
  engine.processOutput("\x1b[3;1Hx"); //The sequence writes on the third row.
  QCOMPARE(spy.count(), 1);
  QCOMPARE(spy.at(0).at(0).toInt(), 2);
  QCOMPARE(spy.at(0).at(1).toInt(), 2);
  QCOMPARE(spy.at(0).at(2).toBool(), false);
}

QTEST_GUILESS_MAIN(VTermEngineTest)
#include "VTermEngineTest.moc"
