//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include <QtTest>

#include <QClipboard>

#include <unistd.h>

#include "ProcessInfo.h"
#include "SessionInfo.h"
#include "TerminalWidget.h"

class TerminalWidgetTest : public QObject{
	Q_OBJECT
private slots:
	void shellOutputIsShown();
	void typedKeysReachProgram();
	void resizeIsPassedOn();
	void idleStateFollowsCommands();
	void doubleClickSelectsWord();
	void pasteSendsClipboard();
	void paintsWithoutShell();
	void localSessionIsDetected();
	void reportedSessionIsUsed();
	void bashLoadsShellIntegration();
	void identityColorsArePainted();
	void gitBranchInPromptIsColored();
	void narrowResizeKeepsOnePrompt();
	void initialInputIsTypedNotRun();
	void wrappedLineIsCopiedAsOneLine();

private:
	//This function counts the pixels of one text cell that have almost the given color.
	int pixelsWithColor(const QImage &image, const TerminalWidget &terminal, int row, int column, const QColor &color);
	bool waitForText(TerminalWidget *terminal, const QString &text);
};

bool TerminalWidgetTest::waitForText(TerminalWidget *terminal, const QString &text){
  return QTest::qWaitFor([terminal, text](){ return terminal->screenText().contains(text); }, 5000);
}

void TerminalWidgetTest::shellOutputIsShown(){
  TerminalWidget terminal;
  terminal.resize(terminal.sizeHint());
  terminal.show();
  QSignalSpy finishedSpy(&terminal, &TerminalWidget::finished);
  QVERIFY(terminal.startProgram("/bin/sh", QStringList(), QDir::tempPath()));
  //The shell calculates the marker. As a result, the typed command line does not contain the marker.
  terminal.writeInput("echo MARK$((40+2))\n");
  QVERIFY(waitForText(&terminal, "MARK42"));
  terminal.writeInput("exit 7\n");
  QVERIFY(finishedSpy.wait(5000));
  QCOMPARE(finishedSpy.at(0).at(0).toInt(), 7);
}

void TerminalWidgetTest::typedKeysReachProgram(){
  TerminalWidget terminal;
  terminal.resize(terminal.sizeHint());
  terminal.show();
  QVERIFY(terminal.startProgram("/bin/sh", QStringList() << "-c" << "read word; echo got-$word; read word", QDir::tempPath()));
  QTest::keyClicks(&terminal, "pear");
  QTest::keyClick(&terminal, Qt::Key_Return);
  QVERIFY(waitForText(&terminal, "got-pear"));
}

void TerminalWidgetTest::resizeIsPassedOn(){
  TerminalWidget terminal;
  terminal.resize(terminal.sizeHint());
  terminal.show();
  QVERIFY(terminal.startProgram("/bin/sh", QStringList() << "-c" << "stty size; read word; stty size; read word", QDir::tempPath()));
  QVERIFY(waitForText(&terminal, "24 80"));
  terminal.resize(terminal.sizeHint() + QSize(200, 100));
  terminal.writeInput("go\n");
  //The terminal now has more rows and more columns than before.
  QVERIFY(QTest::qWaitFor([&terminal](){
    QStringList lines = terminal.screenText().split("\n", Qt::SkipEmptyParts);
    for(const QString &line : lines){
      QStringList numbers = line.split(" ");
      if(numbers.length() == 2 && numbers[0].toInt() > 24 && numbers[1].toInt() > 80){ return true; }
    }
    return false;
  }, 5000));
}

void TerminalWidgetTest::idleStateFollowsCommands(){
  TerminalWidget terminal;
  terminal.resize(terminal.sizeHint());
  terminal.show();
  QVERIFY(!terminal.isIdle()); //The terminal did not start a program before this line.
  QVERIFY(terminal.startProgram("/bin/sh", QStringList() << "-c" << "echo ready; read word", QDir::tempPath()));
  QVERIFY(waitForText(&terminal, "ready"));
  QVERIFY(terminal.isIdle());
}

void TerminalWidgetTest::doubleClickSelectsWord(){
  TerminalWidget terminal;
  terminal.resize(terminal.sizeHint());
  terminal.show();
  QVERIFY(terminal.startProgram("/bin/sh", QStringList() << "-c" << "echo alpha beta gamma; read word", QDir::tempPath()));
  QVERIFY(waitForText(&terminal, "alpha beta gamma"));
  //The word "beta" starts at column 6 of the first row. The test clicks the second letter of this word.
  QFontMetrics metrics(terminal.terminalOptions().font);
  int cellWidth = metrics.horizontalAdvance(QLatin1Char('M'));
  QPoint point(4 + 7 * cellWidth + cellWidth / 2, 4 + metrics.height() / 2);
  QTest::mouseDClick(&terminal, Qt::LeftButton, Qt::NoModifier, point);
  QVERIFY(terminal.hasSelection());
  QCOMPARE(terminal.selectedText(), QString("beta"));
  //The copy operation puts the selected text in the clipboard.
  terminal.copySelection();
  QCOMPARE(QApplication::clipboard()->text(), QString("beta"));
}

void TerminalWidgetTest::pasteSendsClipboard(){
  TerminalWidget terminal;
  terminal.resize(terminal.sizeHint());
  terminal.show();
  QVERIFY(terminal.startProgram("/bin/sh", QStringList() << "-c" << "read word; echo got-$word; read word", QDir::tempPath()));
  QApplication::clipboard()->setText("plum\n");
  terminal.paste();
  QVERIFY(waitForText(&terminal, "got-plum"));
}

void TerminalWidgetTest::paintsWithoutShell(){
  TerminalWidget terminal;
  terminal.resize(400, 300);
  terminal.show();
  QImage image = terminal.grab().toImage();
  QCOMPARE(image.size(), QSize(400, 300));
  //The background of the grid has the color from the options.
  QCOMPARE(image.pixelColor(100, 100).rgb(), terminal.terminalOptions().background.rgb());
}

void TerminalWidgetTest::localSessionIsDetected(){
  TerminalWidget terminal;
  terminal.resize(terminal.sizeHint());
  terminal.show();
  QSignalSpy changedSpy(&terminal, &TerminalWidget::sessionInfoChanged);
  QVERIFY(terminal.startProgram("/bin/sh", QStringList() << "-c" << "cd /; echo ready; read word", QDir::tempPath()));
  QVERIFY(waitForText(&terminal, "ready"));
  //The terminal reads the values a short time after the output stops.
  QVERIFY(changedSpy.count() > 0 || changedSpy.wait(5000));
  SessionInfo *session = terminal.sessionInfo();
  QCOMPARE(terminal.currentDirectory(), QString("/"));
  QCOMPARE(session->localDirectory(), QString("/"));
  QCOMPARE(session->user(), ProcessInfo::details(getpid()).userName);
  QCOMPARE(session->host(), QSysInfo::machineHostName());
  QCOMPARE(session->isRoot(), geteuid() == 0);
  QVERIFY(!session->isRemote());
  QVERIFY(!session->hasShellIntegration());
  QCOMPARE(terminal.promptRow(), -1);
}

void TerminalWidgetTest::reportedSessionIsUsed(){
  TerminalWidget terminal;
  terminal.resize(terminal.sizeHint());
  terminal.show();
  //This program reports its session in the same way as a shell with integration on another host.
  QString script = "echo first line; "
      "printf '\\033]1337;RemoteHost=root@farhost\\007\\033]1337;CurrentDir=/remote/dir\\007\\033]133;A\\007'; "
      "printf 'prompt> \\033]133;B\\007'; read word";
  QVERIFY(terminal.startProgram("/bin/sh", QStringList() << "-c" << script, QDir::tempPath()));
  QVERIFY(waitForText(&terminal, "prompt>"));
  terminal.refreshSessionInfo();
  SessionInfo *session = terminal.sessionInfo();
  QVERIFY(session->hasShellIntegration());
  QCOMPARE(session->user(), QString("root"));
  QCOMPARE(session->host(), QString("farhost"));
  QVERIFY(session->isRoot());
  QVERIFY(session->isRemote());
  QCOMPARE(terminal.currentDirectory(), QString("/remote/dir"));
  //The terminal still knows the directory of the local process.
  QCOMPARE(QDir(session->localDirectory()).canonicalPath(), QDir(QDir::tempPath()).canonicalPath());
  //The prompt started on the second row.
  QCOMPARE(terminal.promptRow(), 1);
  //A terminal that is root has a red frame around its text area.
  QImage image = terminal.grab().toImage();
  QRgb rootRgb = terminal.terminalOptions().rootColor.rgb();
  QCOMPARE(image.pixelColor(0, 0).rgb(), rootRgb);
  QCOMPARE(image.pixelColor(1, image.height() / 2).rgb(), rootRgb);
  QCOMPARE(image.pixelColor(image.width() / 2, image.height() - 1).rgb(), rootRgb);
}

void TerminalWidgetTest::bashLoadsShellIntegration(){
  QString bash = QStandardPaths::findExecutable("bash");
  if(bash.isEmpty()){ QSKIP("bash is not installed"); }
  //The test uses its own home directory. As a result, the test does not depend on the files of the user.
  QTemporaryDir home;
  QVERIFY(home.isValid());
  QFile startFile(home.path() + "/.bashrc");
  QVERIFY(startFile.open(QIODevice::WriteOnly));
  startFile.write("PS1='test-prompt> '\nUSER_FILE_WAS_READ=yes\n");
  startFile.close();
  QByteArray oldHome = qgetenv("HOME");
  qputenv("HOME", home.path().toLocal8Bit());

  TerminalOptions options = TerminalOptions::defaults(QApplication::palette());
  options.shellProgram = bash;
  options.shellIntegrationDirectory = QString(LUMINA_TERMINAL_SOURCE_DIR) + "/shell-integration";
  TerminalWidget terminal(options);
  terminal.resize(terminal.sizeHint());
  terminal.show();
  bool started = terminal.startShell(home.path());
  qputenv("HOME", oldHome);
  QVERIFY(started);

  //The shell read the start file of the user. The terminal shows the prompt from that file.
  QVERIFY(waitForText(&terminal, "test-prompt>"));
  terminal.writeInput("echo read-$USER_FILE_WAS_READ\n");
  QVERIFY(waitForText(&terminal, "read-yes"));
  QVERIFY(QTest::qWaitFor([&terminal](){ return terminal.isIdle(); }, 5000));
  terminal.refreshSessionInfo();
  SessionInfo *session = terminal.sessionInfo();
  QVERIFY(session->hasShellIntegration());
  QCOMPARE(session->user(), ProcessInfo::details(getpid()).userName);
  QVERIFY(!session->isRemote());
  QCOMPARE(QDir(terminal.currentDirectory()).canonicalPath(), QDir(home.path()).canonicalPath());
  QVERIFY(terminal.promptRow() >= 0);

  //The shell reports a new directory with its next prompt.
  terminal.writeInput("cd /; echo moved-$((1+1))\n");
  QVERIFY(waitForText(&terminal, "moved-2"));
  QVERIFY(QTest::qWaitFor([&terminal](){
    terminal.refreshSessionInfo();
    return terminal.currentDirectory() == "/";
  }, 5000));
  //The terminal does not show the marks as text.
  QVERIFY(!terminal.screenText().contains("133"));
  QVERIFY(!terminal.screenText().contains("1337"));

  //This command is a replacement for ssh to a host without integration. The process has the name "ssh"
  //and a target on its command line. The process prints a root prompt and then waits for input.
  terminal.writeInput("(exec -a ssh sh -c 'printf \"root@zeus:~# \"; read word' admin@zeus)\n");
  QVERIFY(QTest::qWaitFor([&terminal](){
    terminal.refreshSessionInfo();
    return terminal.sessionInfo()->isRemote() && terminal.sessionInfo()->isRoot();
  }, 5000));
  QCOMPARE(session->host(), QString("zeus"));
  QCOMPARE(session->user(), QString("root"));
  QVERIFY(!session->hasShellIntegration());
  QVERIFY(session->sshCommand().startsWith("ssh "));
  QVERIFY(session->sshCommand().endsWith(" admin@zeus"));
  QVERIFY(terminal.currentDirectory().isEmpty()); //The terminal does not know the directory on the other host.
  QCOMPARE(session->localDirectory(), QString("/"));
  QVERIFY(!terminal.isIdle());

  //The process stops. Then the terminal is local again.
  terminal.writeInput("\n");
  QVERIFY(QTest::qWaitFor([&terminal](){
    terminal.refreshSessionInfo();
    return terminal.isIdle() && !terminal.sessionInfo()->isRemote();
  }, 5000));
  QVERIFY(!session->isRoot());
  QVERIFY(session->hasShellIntegration());
  QVERIFY(session->sshCommand().isEmpty());
}

int TerminalWidgetTest::pixelsWithColor(const QImage &image, const TerminalWidget &terminal, int row, int column, const QColor &color){
  QFontMetrics metrics(terminal.terminalOptions().font);
  int cellWidth = metrics.horizontalAdvance(QLatin1Char('M'));
  int cellHeight = metrics.height();
  int count = 0;
  for(int y = 4 + row * cellHeight; y < 4 + (row + 1) * cellHeight; y++){
    for(int x = 4 + column * cellWidth; x < 4 + (column + 1) * cellWidth; x++){
      QColor pixel = image.pixelColor(x, y);
      int difference = qAbs(pixel.red() - color.red()) + qAbs(pixel.green() - color.green()) + qAbs(pixel.blue() - color.blue());
      if(difference < 40){ count++; }
    }
  }
  return count;
}

void TerminalWidgetTest::identityColorsArePainted(){
  TerminalWidget terminal;
  terminal.resize(terminal.sizeHint());
  terminal.show();
  QColor rootColor = terminal.terminalOptions().rootColor;
  QColor textColor = terminal.terminalOptions().foreground;
  QColor zeusColor = QColor::fromHsl(SessionInfo::hostHue("zeus"), 200,
      terminal.terminalOptions().background.lightness() < 128 ? 160 : 90);
  //The script prints these rows:
  //- Row 0: A normal user on another host.
  //- Row 1: The root user on another host.
  //- Row 2: The root user on this machine.
  //- Row 3: Text that is not a prompt.
  QString localHost = terminal.sessionInfo()->localHostName();
  QString script = QString("echo 'joe@zeus:~$ ls'; echo 'root@zeus:~# ls'; echo 'root@%1:~# ls'; echo 'root is not here'; read word").arg(localHost);
  QVERIFY(terminal.startProgram("/bin/sh", QStringList() << "-c" << script, QDir::tempPath()));
  QVERIFY(waitForText(&terminal, "root is not here"));
  QImage image = terminal.grab().toImage();

  //Row 0 must have these colors:
  //- "joe" has the normal text color.
  //- "zeus" (from column 4) has its host color.
  //- "$" has the normal text color.
  QVERIFY(pixelsWithColor(image, terminal, 0, 0, textColor) > 0);
  QCOMPARE(pixelsWithColor(image, terminal, 0, 0, rootColor), 0);
  QVERIFY(pixelsWithColor(image, terminal, 0, 4, zeusColor) > 0);
  QCOMPARE(pixelsWithColor(image, terminal, 0, 4, textColor), 0);
  QVERIFY(pixelsWithColor(image, terminal, 0, 10, textColor) > 0);
  //Row 1 must have these colors:
  //- "root" is red.
  //- "zeus" (from column 5) has its host color.
  //- "#" (column 11) is red.
  //- The command has the normal text color.
  QVERIFY(pixelsWithColor(image, terminal, 1, 0, rootColor) > 0);
  QCOMPARE(pixelsWithColor(image, terminal, 1, 0, textColor), 0);
  QVERIFY(pixelsWithColor(image, terminal, 1, 5, zeusColor) > 0);
  QVERIFY(pixelsWithColor(image, terminal, 1, 11, rootColor) > 0);
  QVERIFY(pixelsWithColor(image, terminal, 1, 13, textColor) > 0);
  QCOMPARE(pixelsWithColor(image, terminal, 1, 13, rootColor), 0);
  //Row 2: "root" is red. The name of this machine keeps the normal text color.
  QVERIFY(pixelsWithColor(image, terminal, 2, 0, rootColor) > 0);
  QVERIFY(pixelsWithColor(image, terminal, 2, 5, textColor) > 0);
  //Row 3 is not a prompt. The terminal gives no identity color to the text of this row.
  QCOMPARE(pixelsWithColor(image, terminal, 3, 0, rootColor), 0);
  QVERIFY(pixelsWithColor(image, terminal, 3, 0, textColor) > 0);

  //This terminal is not root. As a result, it has no frame. The corner has the background color.
  QCOMPARE(image.pixelColor(0, 0).rgb(), terminal.terminalOptions().background.rgb());

  //When the identity colors are off, all the text has the normal text color.
  TerminalOptions plainOptions = terminal.terminalOptions();
  plainOptions.identityColors = false;
  terminal.setTerminalOptions(plainOptions);
  image = terminal.grab().toImage();
  QCOMPARE(pixelsWithColor(image, terminal, 1, 0, rootColor), 0);
  QVERIFY(pixelsWithColor(image, terminal, 1, 0, textColor) > 0);
}

void TerminalWidgetTest::gitBranchInPromptIsColored(){
  TerminalOptions options = TerminalOptions::defaults(QApplication::palette());
  options.gitBranchInPrompt = true;
  TerminalWidget terminal(options);
  terminal.resize(terminal.sizeHint());
  terminal.show();
  QColor textColor = options.foreground;
  QColor branchColor = QColor::fromHsl(SessionInfo::hostHue("main"), 200, options.background.lightness() < 128 ? 160 : 90);
  //Row 0 is a prompt with a branch. Row 1 has brackets that are not part of a prompt.
  QString prompt = QString("[joe@%1 src (main)]$ ls").arg(terminal.sessionInfo()->localHostName());
  int branchColumn = prompt.indexOf("main");
  QString script = QString("echo '%1'; echo 'some text (main) here'; read word").arg(prompt);
  QVERIFY(terminal.startProgram("/bin/sh", QStringList() << "-c" << script, QDir::tempPath()));
  QVERIFY(waitForText(&terminal, "some text"));
  QImage image = terminal.grab().toImage();
  //The terminal gives the branch color to the name only. The brackets and the directory do not have this color.
  QVERIFY(pixelsWithColor(image, terminal, 0, branchColumn, branchColor) > 0);
  QCOMPARE(pixelsWithColor(image, terminal, 0, branchColumn, textColor), 0);
  QCOMPARE(pixelsWithColor(image, terminal, 0, branchColumn - 1, branchColor), 0);
  QCOMPARE(pixelsWithColor(image, terminal, 0, branchColumn - 4, branchColor), 0);
  QCOMPARE(pixelsWithColor(image, terminal, 1, 11, branchColor), 0);

  //When the option is off, the name of the branch has the normal text color.
  options.gitBranchInPrompt = false;
  terminal.setTerminalOptions(options);
  image = terminal.grab().toImage();
  QCOMPARE(pixelsWithColor(image, terminal, 0, branchColumn, branchColor), 0);
  QVERIFY(pixelsWithColor(image, terminal, 0, branchColumn, textColor) > 0);
}

void TerminalWidgetTest::narrowResizeKeepsOnePrompt(){
  QString bash = QStandardPaths::findExecutable("bash");
  if(bash.isEmpty()){ QSKIP("bash is not installed"); }
  TerminalWidget terminal;
  terminal.resize(600, 300);
  terminal.show();
  //This shell has no integration. A root shell under sudo is an example of a shell without integration.
  QVERIFY(terminal.startProgram(bash, QStringList() << "--norc" << "--noprofile", QDir::tempPath()));
  terminal.writeInput("PS1='[root@apollo x]# '; clear\n");
  QVERIFY(QTest::qWaitFor([&terminal](){ return terminal.screenText().trimmed() == "[root@apollo x]#"; }, 5000));

  //The test makes the terminal narrower than the prompt in many small steps.
  //The same sequence occurs when the user moves a split handle.
  //The shell draws its prompt again after each step.
  for(int width = 600; width >= 90; width -= 30){
    terminal.resize(width, 300);
    QTest::qWait(60);
  }
  QTest::qWait(300);
  //The terminal wraps the prompt, but the screen contains the prompt one time only.
  QString joined = terminal.screenText().remove('\n');
  QCOMPARE(joined, QString("[root@apollo x]#"));

  for(int width = 90; width <= 600; width += 30){
    terminal.resize(width, 300);
    QTest::qWait(60);
  }
  QTest::qWait(300);
  QCOMPARE(terminal.screenText().trimmed(), QString("[root@apollo x]#"));
  //The shell still runs commands.
  terminal.writeInput("echo ok-$((4+4))\n");
  QVERIFY(waitForText(&terminal, "ok-8"));
}

void TerminalWidgetTest::initialInputIsTypedNotRun(){
  QString bash = QStandardPaths::findExecutable("bash");
  if(bash.isEmpty()){ QSKIP("bash is not installed"); }
  TerminalOptions options = TerminalOptions::defaults(QApplication::palette());
  options.shellProgram = bash;
  TerminalWidget terminal(options);
  terminal.resize(terminal.sizeHint());
  terminal.show();
  //When the shell is ready, the text comes into view on the command line. The terminal does not send Enter.
  terminal.setInitialInput("echo typed-$((5+5))");
  QVERIFY(terminal.startShell(QDir::tempPath()));
  QVERIFY(waitForText(&terminal, "echo typed-$((5+5))"));
  QTest::qWait(300);
  QVERIFY(!terminal.screenText().contains("typed-10")); //The shell did not run the command.
  QVERIFY(terminal.isIdle());
  //The terminal writes the text one time only.
  QCOMPARE(terminal.screenText().count("echo typed"), 1);
  //The Enter key runs the command.
  terminal.writeInput("\n");
  QVERIFY(waitForText(&terminal, "typed-10"));
}

void TerminalWidgetTest::wrappedLineIsCopiedAsOneLine(){
  TerminalWidget terminal;
  terminal.resize(terminal.sizeHint()); //The terminal has 80 columns.
  terminal.show();
  //The script prints a line of 200 characters that contains spaces. Then the script prints two short lines.
  QString longLine = QString("word%1 ").repeated(1).arg(0);
  longLine.clear();
  for(int number = 0; longLine.length() < 200; number++){ longLine += QString("part%1 ").arg(number); }
  longLine = longLine.trimmed();
  QString script = QString("echo '%1'; echo second; echo third; read word").arg(longLine);
  QVERIFY(terminal.startProgram("/bin/sh", QStringList() << "-c" << script, QDir::tempPath()));
  QVERIFY(waitForText(&terminal, "third"));

  //The test moves the mouse with the button pressed. This selects the text from the first row down to the row of "third".
  QFontMetrics metrics(terminal.terminalOptions().font);
  int cellWidth = metrics.horizontalAdvance(QLatin1Char('M'));
  int cellHeight = metrics.height();
  int rowsOfLongLine = (longLine.length() + 79) / 80;
  QPoint start(4 + cellWidth / 2, 4 + cellHeight / 2);
  QPoint end(4 + 4 * cellWidth + cellWidth / 2, 4 + (rowsOfLongLine + 1) * cellHeight + cellHeight / 2);
  QTest::mousePress(&terminal, Qt::LeftButton, Qt::NoModifier, start);
  QTest::mouseMove(&terminal, end);
  QTest::mouseRelease(&terminal, Qt::LeftButton, Qt::NoModifier, end);
  QVERIFY(terminal.hasSelection());
  //The selected text contains the long line as one line. The selected text keeps the real line breaks.
  QCOMPARE(terminal.selectedText(), longLine + "\nsecond\nthird");
}

QTEST_MAIN(TerminalWidgetTest)
#include "TerminalWidgetTest.moc"
