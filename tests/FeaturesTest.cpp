//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
//  This file tests these functions:
//  - The git branch.
//  - The find function.
//  - The history files and the search in them.
//  - The saved ssh targets.
//  - The settings pages for these functions.
//  - The marker of the active split.
//===========================================
#include <QtTest>

#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QTabBar>
#include <QTabWidget>

#include "ConfigDialog.h"
#include "FindBar.h"
#include "GitBranch.h"
#include "HistoryLogger.h"
#include "HistorySearch.h"
#include "HistorySearchDialog.h"
#include "MainWindow.h"
#include "SessionInfo.h"
#include "Settings.h"
#include "TabBarStyle.h"
#include "TabPage.h"
#include "TerminalFactory.h"
#include "TerminalWidget.h"

class FeaturesTest : public QObject{
	Q_OBJECT
private slots:
	void init();
	void cleanup();

	void gitBranchIsFound();
	void gitBranchInTabText();

	void sshTargetsAreSaved();
	void colorsAreSaved();
	void sshTargetsInMenu();
	void sshTargetOpensTabAndConnects();
	void configDialogEditsSshTargets();
	void configDialogSavesColorsAndHistory();
	void gitBranchIsAddedToThePrompt();

	void findWalksThroughMatches();
	void findScrollsIntoView();
	void findBarDrivesTheTerminal();

	void commandIsReportedWithIntegration();
	void commandIsReportedWithoutIntegration();

	void codesAreRemovedFromSavedOutput();
	void loggerWritesPrivateFiles();
	void historyIsSavedAndFound();
	void hiddenInputIsNotSaved();
	void historyCanBeSwitchedOnAndOff();
	void historySearchWindowShowsMatches();

	void activeSplitIsMarked();

private:
	QTemporaryDir *directory;
	Settings *settings;

	bool waitForText(TerminalWidget *terminal, const QString &text);
	bool waitForShell(TerminalWidget *terminal);
	void writeFile(const QString &path, const QByteArray &content);
	QByteArray readFile(const QString &path);
	//This function makes a terminal that shows the given lines and then waits.
	TerminalWidget* terminalWithLines(const QStringList &lines, int scrollbackLines);
};

void FeaturesTest::init(){
  directory = new QTemporaryDir();
  settings = new Settings(directory->path() + "/test.conf");
  settings->setConfirmClose(false);
}

void FeaturesTest::cleanup(){
  const QWidgetList windows = QApplication::topLevelWidgets();
  for(QWidget *window : windows){ window->close(); }
  QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  QCoreApplication::processEvents();
  delete settings;
  delete directory;
}

bool FeaturesTest::waitForText(TerminalWidget *terminal, const QString &text){
  return QTest::qWaitFor([terminal, text](){ return terminal->screenText().contains(text); }, 5000);
}

bool FeaturesTest::waitForShell(TerminalWidget *terminal){
  return QTest::qWaitFor([terminal](){ return terminal->isIdle(); }, 5000);
}

void FeaturesTest::writeFile(const QString &path, const QByteArray &content){
  QDir().mkpath(QFileInfo(path).absolutePath());
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write(content);
}

QByteArray FeaturesTest::readFile(const QString &path){
  QFile file(path);
  if(!file.open(QIODevice::ReadOnly)){ return QByteArray(); }
  return file.readAll();
}

TerminalWidget* FeaturesTest::terminalWithLines(const QStringList &lines, int scrollbackLines){
  TerminalOptions options = TerminalOptions::defaults(QApplication::palette());
  options.scrollbackLines = scrollbackLines;
  TerminalWidget *terminal = new TerminalWidget(options);
  terminal->resize(terminal->sizeHint());
  terminal->show();
  QString dataFile = directory->path() + "/lines.txt";
  writeFile(dataFile, lines.join("\n").toUtf8() + "\n");
  terminal->startProgram("/bin/sh", QStringList() << "-c" << QString("cat '%1'; echo end-of-lines; read word").arg(dataFile), QDir::tempPath());
  if(!waitForText(terminal, "end-of-lines")){ qWarning("the lines did not appear"); }
  return terminal;
}

// --- Git branch ---
void FeaturesTest::gitBranchIsFound(){
  QString repository = directory->path() + "/repo";
  writeFile(repository + "/.git/HEAD", "ref: refs/heads/feature-x\n");
  QDir().mkpath(repository + "/src/deep/er");
  QCOMPARE(GitBranch::find(repository), QString("feature-x"));
  QCOMPARE(GitBranch::find(repository + "/src/deep/er"), QString("feature-x"));
  //The branch name contains a slash.
  writeFile(repository + "/.git/HEAD", "ref: refs/heads/fix/issue-12\n");
  QCOMPARE(GitBranch::find(repository + "/src"), QString("fix/issue-12"));
  //No branch is checked out. The result is the start of the commit id.
  writeFile(repository + "/.git/HEAD", "0123456789abcdef0123456789abcdef01234567\n");
  QCOMPARE(GitBranch::find(repository), QString("0123456"));
  //This is a work tree. The ".git" entry is a file that points to the real directory.
  QString workTree = directory->path() + "/tree";
  writeFile(directory->path() + "/elsewhere/HEAD", "ref: refs/heads/side\n");
  writeFile(workTree + "/.git", QString("gitdir: %1/elsewhere\n").arg(directory->path()).toUtf8());
  QCOMPARE(GitBranch::find(workTree), QString("side"));
  //This directory is not a repository.
  QDir().mkpath(directory->path() + "/plain");
  QString plainResult = GitBranch::find(directory->path() + "/plain");
  //On some computers, the temporary directory itself can be in a repository.
  //Make sure only that the result is not one of the branches of this test.
  QVERIFY(plainResult != "feature-x" && plainResult != "side");
  QVERIFY(GitBranch::find(QString()).isEmpty());
  QVERIFY(GitBranch::find("/this/does/not/exist").isEmpty());
}

void FeaturesTest::gitBranchInTabText(){
  QString repository = directory->path() + "/repo";
  writeFile(repository + "/.git/HEAD", "ref: refs/heads/feature-x\n");
  MainWindow *window = MainWindow::openWindow(settings, repository);
  TabPage *page = window->currentPage();
  TerminalWidget *terminal = window->currentTerminal();
  QVERIFY(waitForShell(terminal));
  QVERIFY(QTest::qWaitFor([terminal](){
    terminal->refreshSessionInfo();
    return !terminal->currentDirectory().isEmpty();
  }, 5000));
  //The option is off by default.
  QVERIFY(!window->tabTextOf(page).contains("feature-x"));
  settings->setShowGitBranch(true);
  QTRY_VERIFY(window->tabTextOf(page).endsWith("[feature-x]"));
  //The tab bar shows the branch name in the color that TabBarStyle makes from the name.
  QTabBar *bar = window->findChild<QTabWidget*>()->tabBar();
  bool darkTheme = (bar->palette().color(QPalette::Window).lightness() < 128);
  QRgb branchRgb = TabBarStyle::branchColor("feature-x", darkTheme).rgb();
  auto coloredPixels = [bar, branchRgb](){
    QImage image = bar->grab().toImage();
    int count = 0;
    for(int y = 0; y < image.height(); y++){
      for(int x = 0; x < image.width(); x++){
        if(image.pixel(x, y) == branchRgb){ count++; }
      }
    }
    return count;
  };
  QVERIFY(coloredPixels() > 0);
  //When the identity colors are off, the tab bar does not use this color.
  settings->setIdentityColors(false);
  QCOMPARE(coloredPixels(), 0);
  settings->setIdentityColors(true);
  QVERIFY(coloredPixels() > 0);
  //The branch changes, but the directory does not change.
  //The tab text shows the new branch at the next prompt.
  writeFile(repository + "/.git/HEAD", "ref: refs/heads/other\n");
  terminal->writeInput("echo again\n");
  QTRY_VERIFY(window->tabTextOf(page).endsWith("[other]"));
  settings->setShowGitBranch(false);
  QTRY_VERIFY(!window->tabTextOf(page).contains("[other]"));
}

// --- Saved ssh targets and colors ---
void FeaturesTest::sshTargetsAreSaved(){
  QString file = directory->path() + "/targets.conf";
  {
    Settings writer(file);
    QVERIFY(writer.sshTargets().isEmpty());
    //The list has only one target. The file format can change such a list into plain text.
    //Settings must prevent this change.
    writer.setSshTargets(QStringList() << "admin@zeus");
  }
  QCOMPARE(Settings(file).sshTargets(), QStringList() << "admin@zeus");
  {
    Settings writer(file);
    //Settings cleans the list. It removes these items:
    //- The unnecessary spaces.
    //- The empty entries.
    //- The duplicate entries.
    writer.setSshTargets(QStringList() << "  admin@zeus " << "" << "-p 2222  root@hera" << "admin@zeus" << "q5@192.168.1.194");
  }
  QCOMPARE(Settings(file).sshTargets(), QStringList() << "admin@zeus" << "-p 2222 root@hera" << "q5@192.168.1.194");
  {
    Settings writer(file);
    writer.setSshTargets(QStringList());
  }
  QVERIFY(Settings(file).sshTargets().isEmpty());
}

void FeaturesTest::colorsAreSaved(){
  QVERIFY(!settings->paletteColor(4).isValid());
  QVERIFY(!settings->rootColor().isValid());
  TerminalOptions builtIn = TerminalFactory::options(settings, QPalette());
  settings->setPaletteColor(4, QColor("#123456"));
  settings->setRootColor(QColor("#ff00ff"));
  settings->setCursorBlink(true);
  TerminalOptions options = TerminalFactory::options(settings, QPalette());
  QCOMPARE(options.palette[4], QColor("#123456"));
  QCOMPARE(options.palette[5], builtIn.palette[5]);
  QCOMPARE(options.rootColor, QColor("#ff00ff"));
  QVERIFY(options.cursorBlink);
  //An invalid color brings the built-in color back.
  settings->setPaletteColor(4, QColor());
  QCOMPARE(TerminalFactory::options(settings, QPalette()).palette[4], builtIn.palette[4]);
  //The default history directory is ~/.lterm.
  QCOMPARE(settings->historyDirectory(), QDir::homePath() + "/.lterm");
  QVERIFY(!settings->historyEnabled());
}

void FeaturesTest::sshTargetsInMenu(){
  settings->setSshTargets(QStringList() << "admin@zeus");
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  QMenu *menu = nullptr;
  const QList<QMenu*> menus = window->findChildren<QMenu*>();
  for(QMenu *candidate : menus){
    if(candidate->title() == "SSH"){ menu = candidate; }
  }
  QVERIFY(menu != nullptr);
  auto actionTexts = [menu](){
    QStringList texts;
    const QList<QAction*> actions = menu->actions();
    for(QAction *action : actions){
      if(!action->isSeparator()){ texts << action->text(); }
    }
    return texts;
  };
  QCOMPARE(actionTexts(), QStringList() << "admin@zeus" << "Edit SSH Targets...");
  //The menu shows a change of the settings immediately.
  settings->setSshTargets(QStringList() << "admin@zeus" << "root@hera");
  QCOMPARE(actionTexts(), QStringList() << "admin@zeus" << "root@hera" << "Edit SSH Targets...");
  settings->setSshTargets(QStringList());
  QCOMPARE(actionTexts(), QStringList() << "Edit SSH Targets...");
}

void FeaturesTest::sshTargetOpensTabAndConnects(){
  //A substitute for ssh is at the start of the search path.
  //As a result, the test makes no real connection.
  QString fakeDirectory = directory->path() + "/bin";
  writeFile(fakeDirectory + "/ssh", "#!/bin/sh\necho \"stand-in ssh got: $*\"\nread word\n");
  QFile::setPermissions(fakeDirectory + "/ssh", QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
  QByteArray oldPath = qgetenv("PATH");
  qputenv("PATH", fakeDirectory.toLocal8Bit() + ":" + oldPath);
  //The test uses a plain shell. Then the start files of the user cannot change the search path.
  settings->setShellIntegration(false);

  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  QCOMPARE(window->tabCount(), 1);
  TabPage *page = window->openSshTab("-p 2222 admin@zeus");
  qputenv("PATH", oldPath);
  QCOMPARE(window->tabCount(), 2);
  QCOMPARE(window->currentPage(), page);
  TerminalWidget *terminal = page->currentTerminal();
  QVERIFY(waitForText(terminal, "stand-in ssh got: -p 2222 admin@zeus"));
  //When the connection ends, the tab stays open with its local shell.
  terminal->writeInput("\n");
  QVERIFY(waitForShell(terminal));
  QCOMPARE(window->tabCount(), 2);
}

void FeaturesTest::configDialogEditsSshTargets(){
  settings->setSshTargets(QStringList() << "admin@zeus");
  ConfigDialog dialog(settings);
  dialog.showPage(ConfigDialog::SshPage);
  QCOMPARE(dialog.findChild<QTabWidget*>()->currentIndex(), int(ConfigDialog::SshPage));
  QCOMPARE(dialog.sshTargets(), QStringList() << "admin@zeus");
  dialog.addSshTarget("root@hera");
  dialog.addSshTarget("ssh  -p 22 q5@apollo"); //The dialog removes the word ssh at the start.
  dialog.addSshTarget("root@hera");            //The dialog adds no duplicate entry.
  dialog.addSshTarget("   ");
  QCOMPARE(dialog.sshTargets(), QStringList() << "admin@zeus" << "root@hera" << "-p 22 q5@apollo");
  //The dialog saves nothing before Apply.
  QCOMPARE(settings->sshTargets(), QStringList() << "admin@zeus");
  //When the user typed text but did not add it to the list, Apply adds this text.
  QLineEdit *edit = nullptr;
  const QList<QLineEdit*> edits = dialog.findChildren<QLineEdit*>();
  for(QLineEdit *candidate : edits){
    if(candidate->placeholderText() == "user@server"){ edit = candidate; }
  }
  QVERIFY(edit != nullptr);
  edit->setText("typed@host");
  dialog.apply();
  QCOMPARE(settings->sshTargets(), QStringList() << "admin@zeus" << "root@hera" << "-p 22 q5@apollo" << "typed@host");
  //Remove the first target.
  QListWidget *list = dialog.findChild<QListWidget*>();
  list->setCurrentRow(0);
  delete list->currentItem();
  dialog.apply();
  QCOMPARE(settings->sshTargets(), QStringList() << "root@hera" << "-p 22 q5@apollo" << "typed@host");
}

void FeaturesTest::configDialogSavesColorsAndHistory(){
  ConfigDialog dialog(settings);
  //When the user changes nothing on the pages, Apply writes no unwanted values.
  dialog.apply();
  QVERIFY(!settings->historyEnabled());
  QVERIFY(!settings->paletteColor(0).isValid());
  QVERIFY(!settings->rootColor().isValid());
  QCOMPARE(settings->historyDirectory(), QDir::homePath() + "/.lterm");
  QVERIFY(!settings->showGitBranch());
  QVERIFY(!settings->cursorBlink());

  //Set the history to on and use a different directory.
  QCheckBox *historyBox = nullptr;
  const QList<QCheckBox*> boxes = dialog.findChildren<QCheckBox*>();
  for(QCheckBox *box : boxes){
    if(box->text().startsWith("Save everything")){ historyBox = box; }
    if(box->text().startsWith("Show the git branch")){ box->setChecked(true); }
    if(box->text() == "Blinking cursor"){ box->setChecked(true); }
  }
  QVERIFY(historyBox != nullptr);
  historyBox->setChecked(true);
  QLineEdit *directoryEdit = nullptr;
  const QList<QLineEdit*> edits = dialog.findChildren<QLineEdit*>();
  for(QLineEdit *candidate : edits){
    if(candidate->text() == QDir::homePath() + "/.lterm"){ directoryEdit = candidate; }
  }
  QVERIFY(directoryEdit != nullptr);
  directoryEdit->setText(directory->path() + "/history");
  dialog.apply();
  QVERIFY(settings->historyEnabled());
  QCOMPARE(settings->historyDirectory(), directory->path() + "/history");
  QVERIFY(settings->showGitBranch());
  QVERIFY(settings->gitBranchInPrompt());
  QVERIFY(settings->cursorBlink());
}

void FeaturesTest::gitBranchIsAddedToThePrompt(){
  QString bash = QStandardPaths::findExecutable("bash");
  QString git = QStandardPaths::findExecutable("git");
  if(bash.isEmpty() || git.isEmpty()){ QSKIP("bash or git is not installed"); }
  QTemporaryDir home;
  //This is the prompt format of the project owner.
  writeFile(home.path() + "/.bashrc", "PS1='[\\u@\\h \\W]\\$ '\n");
  QCOMPARE(QProcess::execute(git, QStringList() << "init" << "-q" << "-b" << "feature-x" << home.path() + "/repo"), 0);
  QByteArray oldHome = qgetenv("HOME");
  qputenv("HOME", home.path().toLocal8Bit());
  TerminalOptions options = TerminalOptions::defaults(QApplication::palette());
  options.shellProgram = bash;
  options.shellIntegrationDirectory = QString(LUMINA_TERMINAL_SOURCE_DIR) + "/shell-integration";
  options.gitBranchInPrompt = true;
  TerminalWidget terminal(options);
  terminal.resize(terminal.sizeHint());
  terminal.show();
  bool started = terminal.startShell(home.path());
  qputenv("HOME", oldHome);
  QVERIFY(started);
  //Outside a repository, the prompt does not change.
  QVERIFY(waitForText(&terminal, "]$"));
  QVERIFY(!terminal.screenText().contains("("));
  terminal.writeInput("cd repo\n");
  QVERIFY(waitForText(&terminal, " repo (feature-x)]$"));
  //The next prompt shows a change of branch.
  terminal.writeInput("git symbolic-ref HEAD refs/heads/other\n");
  QVERIFY(waitForText(&terminal, " repo (other)]$"));
  //The prompt does not change the exit status of a command.
  terminal.writeInput("false; echo status-$?\n");
  QVERIFY(waitForText(&terminal, "status-1"));
  terminal.writeInput("false\n");
  QVERIFY(waitForShell(&terminal));
  terminal.writeInput("echo kept-$?\n");
  QVERIFY(waitForText(&terminal, "kept-1"));
  //When the shell goes out of the repository, the prompt shows no branch again.
  terminal.writeInput("cd ..; echo left\n");
  QVERIFY(waitForText(&terminal, "left"));
  QTRY_VERIFY(!terminal.screenText().trimmed().endsWith(")]$"));

  //Without the option, the terminal does not change the prompt.
  options.gitBranchInPrompt = false;
  TerminalWidget plain(options);
  plain.resize(plain.sizeHint());
  plain.show();
  qputenv("HOME", home.path().toLocal8Bit());
  started = plain.startShell(home.path() + "/repo");
  qputenv("HOME", oldHome);
  QVERIFY(started);
  QVERIFY(waitForText(&plain, " repo]$"));
}

// --- Find ---
void FeaturesTest::findWalksThroughMatches(){
  TerminalWidget *terminal = terminalWithLines(QStringList() << "alpha one" << "beta" << "Alpha two" << "gamma alpha three alpha four", 100);
  //A backward search gives the newest match first. This is the last "alpha" of the last line.
  QVERIFY(terminal->findText("alpha", true, false));
  QVERIFY(terminal->hasSelection());
  QCOMPARE(terminal->selectedText(), QString("alpha"));
  QStringList found;
  //Each subsequent call gives the match before the current match.
  for(int count = 0; count < 3; count++){ QVERIFY(terminal->findText("alpha", true, false)); }
  QCOMPARE(terminal->selectedText(), QString("alpha")); //This is the match in "alpha one" in the first line.
  //One more call starts again at the bottom.
  QVERIFY(terminal->findText("alpha", true, false));
  //A forward search from there goes back to the top.
  QVERIFY(terminal->findText("alpha", false, false));
  QCOMPARE(terminal->selectedText(), QString("alpha"));

  //These tests are for uppercase and lowercase letters.
  QVERIFY(terminal->findText("ALPHA", true, false));
  QCOMPARE(terminal->selectedText(), QString("alpha"));
  QVERIFY(!terminal->findText("ALPHA", true, true));
  QVERIFY(!terminal->hasSelection());
  QVERIFY(terminal->findText("Alpha", true, true));
  QCOMPARE(terminal->selectedText(), QString("Alpha"));
  //Only one match has this case. The next call finds the same match again.
  QVERIFY(terminal->findText("Alpha", true, true));
  QCOMPARE(terminal->selectedText(), QString("Alpha"));

  QVERIFY(!terminal->findText("not in here", true, false));
  QVERIFY(!terminal->findText("", true, false));
  delete terminal;
}

void FeaturesTest::findScrollsIntoView(){
  QStringList lines;
  for(int number = 1; number <= 300; number++){ lines << QString("line number %1").arg(number); }
  lines[9] = "the needle is here";
  TerminalWidget *terminal = terminalWithLines(lines, 1000);
  //The line is far above the screen.
  QVERIFY(!terminal->screenText().contains("needle"));
  QVERIFY(terminal->findText("needle", true, false));
  QCOMPARE(terminal->selectedText(), QString("needle"));
  //The view moved to the match. The scroll bar is not at the bottom now.
  QScrollBar *bar = terminal->findChild<QScrollBar*>();
  QVERIFY(bar->value() < bar->maximum());
  //When the user types, the view goes back to the bottom. scrollToBottom() does the same.
  terminal->scrollToBottom();
  QCOMPARE(bar->value(), bar->maximum());
  delete terminal;
}

void FeaturesTest::findBarDrivesTheTerminal(){
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  TerminalWidget *terminal = window->currentTerminal();
  QVERIFY(waitForShell(terminal));
  terminal->writeInput("echo first-$((1+1)) marker; echo second marker\n");
  QVERIFY(waitForText(terminal, "first-2 marker"));
  FindBar *bar = window->findChild<FindBar*>();
  QVERIFY(bar != nullptr);
  QVERIFY(!bar->isVisible());
  window->showFindBar();
  QVERIFY(bar->isVisible());
  //The search starts immediately when the user types.
  QLineEdit *edit = bar->findChild<QLineEdit*>();
  QTest::keyClicks(edit, "first-2");
  QTRY_COMPARE(terminal->selectedText(), QString("first-2"));
  //This text does not occur in the terminal.
  QTest::keyClicks(edit, "xyz");
  QTRY_VERIFY(!terminal->hasSelection());
  bool notFoundShown = false;
  const QList<QLabel*> labels = bar->findChildren<QLabel*>();
  for(QLabel *label : labels){
    if(label->text() == "Not found"){ notFoundShown = true; }
  }
  QVERIFY(notFoundShown);
  //The Escape key closes the bar.
  QTest::keyClick(edit, Qt::Key_Escape);
  QVERIFY(!bar->isVisible());
}

// --- Commands for the history ---
void FeaturesTest::commandIsReportedWithIntegration(){
  QString bash = QStandardPaths::findExecutable("bash");
  if(bash.isEmpty()){ QSKIP("bash is not installed"); }
  QTemporaryDir home;
  writeFile(home.path() + "/.bashrc", "PS1='test-prompt> '\n");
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
  QVERIFY(waitForText(&terminal, "test-prompt>"));
  QVERIFY(QTest::qWaitFor([&terminal](){ return terminal.promptRow() >= 0; }, 5000));

  QSignalSpy spy(&terminal, &TerminalWidget::commandEntered);
  terminal.writeInput("echo hello   there\n");
  QVERIFY(spy.count() > 0 || spy.wait(5000));
  QCOMPARE(spy.at(0).at(0).toString(), QString("echo hello   there"));
  //An empty line is not a command.
  QVERIFY(waitForShell(&terminal));
  spy.clear();
  terminal.writeInput("\n");
  QTest::qWait(400);
  QCOMPARE(spy.count(), 0);
  //The terminal reports a command that is longer than the terminal width as one line.
  QString longCommand = "echo " + QString("word ").repeated(30).trimmed();
  QVERIFY(longCommand.length() > 100);
  terminal.writeInput(longCommand.toUtf8() + "\n");
  QVERIFY(spy.count() > 0 || spy.wait(5000));
  QCOMPARE(spy.at(0).at(0).toString(), longCommand);
}

void FeaturesTest::commandIsReportedWithoutIntegration(){
  QString bash = QStandardPaths::findExecutable("bash");
  if(bash.isEmpty()){ QSKIP("bash is not installed"); }
  TerminalWidget terminal;
  terminal.resize(terminal.sizeHint());
  terminal.show();
  //There is no integration.
  //The terminal reads the command from the prompt line when the user presses Enter.
  QVERIFY(terminal.startProgram(bash, QStringList() << "--norc" << "--noprofile", QDir::tempPath()));
  terminal.writeInput("PS1='[root@zeus ~]# '; clear\n");
  QVERIFY(QTest::qWaitFor([&terminal](){ return terminal.screenText().trimmed() == "[root@zeus ~]#"; }, 5000));
  QSignalSpy spy(&terminal, &TerminalWidget::commandEntered);
  QTest::keyClicks(&terminal, "systemctl status");
  QVERIFY(waitForText(&terminal, "# systemctl status"));
  QTest::keyClick(&terminal, Qt::Key_Return);
  QCOMPARE(spy.count(), 1);
  QCOMPARE(spy.at(0).at(0).toString(), QString("systemctl status"));
  //Enter on the empty prompt is not a command.
  QVERIFY(waitForShell(&terminal));
  QTest::qWait(300);
  QTest::keyClick(&terminal, Qt::Key_Return);
  QCOMPARE(spy.count(), 1);
}

// --- History files ---
void FeaturesTest::codesAreRemovedFromSavedOutput(){
  QByteArray raw = "\x1b]0;window title\x07\x1b[1;31mred\x1b[0m plain\r\n"
      "\x1b]133;A\x1b\\prompt$ \x1b[?2004hls\x1b[K\r\n"
      "tab\there\x1b(B done\r\n";
  QString plain = HistorySearch::plainText(raw);
  QCOMPARE(plain, QString("red plain\nprompt$ ls\ntab\there done\n"));
  //Text without codes does not change. This is also true for characters that are not ASCII.
  QCOMPARE(HistorySearch::plainText(QString::fromUtf8("größe 日本\n").toUtf8()), QString::fromUtf8("größe 日本\n"));
}

void FeaturesTest::loggerWritesPrivateFiles(){
  QString historyDirectory = directory->path() + "/history";
  HistoryLogger logger(historyDirectory, "apollo.example.org", 2, 3, 1);
  QString base = logger.baseName();
  //The format of the name is timestamp-host-window-tab-pane.
  QRegularExpression pattern("/\\d{8}-\\d{6}-apollo\\.example\\.org-w2-t3-p1$");
  QVERIFY2(pattern.match(base).hasMatch(), qPrintable(base));
  //The logger creates no file and no directory before it has data to write.
  QVERIFY(!QDir(historyDirectory).exists());
  logger.writeOutput("first \x1b[1mbold\x1b[0m\r\n");
  logger.writeOutput("second\r\n");
  logger.writeCommand("root", "zeus", "/etc", "cat hosts\tand more");
  logger.writeCommand("q5", "apollo", "/home/q5", "line one\nline two");
  //The data is in the files immediately. It is not necessary to close the files.
  QCOMPARE(readFile(base + ".log"), QByteArray("first \x1b[1mbold\x1b[0m\r\nsecond\r\n"));
  QStringList commandLines = QString::fromUtf8(readFile(base + ".commands")).split('\n', Qt::SkipEmptyParts);
  QCOMPARE(commandLines.count(), 2);
  QStringList fields = commandLines[0].split('\t');
  QCOMPARE(fields.count(), 4);
  QVERIFY(QDateTime::fromString(fields[0], Qt::ISODate).isValid());
  QCOMPARE(fields[1], QString("root@zeus"));
  QCOMPARE(fields[2], QString("/etc"));
  QCOMPARE(fields[3], QString("cat hosts and more"));
  QCOMPARE(commandLines[1].split('\t')[3], QString("line one\\nline two"));
  //Only the owner can read the directory and the files.
  QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
      | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
  QCOMPARE(QFileInfo(historyDirectory).permissions() & others, QFileDevice::Permissions());
  QCOMPARE(QFileInfo(base + ".log").permissions() & others, QFileDevice::Permissions());
  QCOMPARE(QFileInfo(base + ".commands").permissions() & others, QFileDevice::Permissions());
  //A second logger with the same numbers in the same second receives a different name.
  HistoryLogger second(historyDirectory, "apollo.example.org", 2, 3, 1);
  QVERIFY(second.baseName() != base);
  QVERIFY(HistorySearch::directorySize(historyDirectory) > 0);
}

void FeaturesTest::historyIsSavedAndFound(){
  QString historyDirectory = directory->path() + "/history";
  settings->setHistoryDirectory(historyDirectory);
  settings->setHistoryEnabled(true);
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  TabPage *page = window->currentPage();
  TerminalWidget *terminal = window->currentTerminal();
  QString base = page->historyBaseName(terminal);
  QVERIFY(base.startsWith(historyDirectory + "/"));
  QVERIFY(waitForShell(terminal));
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->promptRow() >= 0 || !terminal->screenText().trimmed().isEmpty(); }, 5000));
  QTest::qWait(300);
  terminal->writeInput("echo saved-$((20+22))-output\n");
  QVERIFY(waitForText(terminal, "saved-42-output"));

  //The output file contains the text that the terminal showed.
  //The command file contains the command.
  QTRY_VERIFY(HistorySearch::plainText(readFile(base + ".log")).contains("saved-42-output"));
  QTRY_VERIFY(readFile(base + ".commands").contains("echo saved-$((20+22))-output"));
  QString commandLine = QString::fromUtf8(readFile(base + ".commands")).split('\n', Qt::SkipEmptyParts).first();
  QStringList fields = commandLine.split('\t');
  QCOMPARE(fields.count(), 4);
  QVERIFY(fields[1].contains("@"));
  QCOMPARE(QDir(fields[2]).canonicalPath(), QDir(QDir::tempPath()).canonicalPath());

  //A second terminal in a split has its own files.
  TerminalWidget *second = page->split(Qt::Horizontal);
  QString secondBase = page->historyBaseName(second);
  QVERIFY(secondBase != base);
  QVERIFY(secondBase.endsWith("-p2"));

  //The search finds the output and the command. The results contain no color codes.
  QList<HistoryMatch> matches = HistorySearch::search(historyDirectory, "SAVED-42", 100);
  QVERIFY(matches.count() >= 1);
  QVERIFY(matches.first().text.contains("saved-42-output"));
  QVERIFY(matches.first().lineNumber > 0);
  QVERIFY(HistorySearch::search(historyDirectory, "no such text anywhere", 100).isEmpty());
  QCOMPARE(HistorySearch::search(historyDirectory, "saved", 1).count(), 1); //The limit is one result.
}

void FeaturesTest::hiddenInputIsNotSaved(){
  QString historyDirectory = directory->path() + "/history";
  settings->setHistoryDirectory(historyDirectory);
  settings->setHistoryEnabled(true);
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  TerminalWidget *terminal = window->currentTerminal();
  QString base = window->currentPage()->historyBaseName(terminal);
  //Wait for the first prompt. Before the shell is ready, the system itself shows typed text.
  //Each terminal has this behavior. It is then correct that the log contains this text.
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->promptRow() >= 0; }, 5000));
  //A program asks for a password. The terminal does not show the typed text.
  terminal->writeInput("stty -echo; printf 'Password: '; read secret; stty echo; echo; echo got-${#secret}-characters\n");
  //Wait for the question itself at the start of a line.
  //Do not use the command line, which also contains this word.
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->screenText().contains("\nPassword:"); }, 5000));
  QTest::qWait(200);
  QTest::keyClicks(terminal, "hunter2-secret");
  QTest::keyClick(terminal, Qt::Key_Return);
  QVERIFY(waitForText(terminal, "got-14-characters"));
  QTRY_VERIFY(readFile(base + ".log").contains("got-14-characters"));
  //The password is not in the output file and not in the command file.
  QVERIFY2(!readFile(base + ".log").contains("hunter2"), readFile(base + ".log").toPercentEncoding(" :;'$(){}#-=/[]@~").constData());
  QVERIFY2(!readFile(base + ".commands").contains("hunter2"), readFile(base + ".commands").constData());
}

void FeaturesTest::historyCanBeSwitchedOnAndOff(){
  QString historyDirectory = directory->path() + "/history";
  settings->setHistoryDirectory(historyDirectory);
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  TabPage *page = window->currentPage();
  TerminalWidget *terminal = window->currentTerminal();
  //The history is off by default. The terminal writes nothing.
  QVERIFY(page->historyBaseName(terminal).isEmpty());
  QVERIFY(waitForShell(terminal));
  terminal->writeInput("echo before-$((1+1))\n");
  QVERIFY(waitForText(terminal, "before-2"));
  QVERIFY(!QDir(historyDirectory).exists());

  //The test sets the history to on while the terminal is in operation.
  //The terminal saves the data from this moment.
  settings->setHistoryEnabled(true);
  QString base = page->historyBaseName(terminal);
  QVERIFY(!base.isEmpty());
  terminal->writeInput("echo during-$((2+2))\n");
  QVERIFY(waitForText(terminal, "during-4"));
  QTRY_VERIFY(readFile(base + ".log").contains("during-4"));
  QVERIFY(!readFile(base + ".log").contains("before-2"));

  //The history becomes off. The file stays, and the terminal adds no more data.
  settings->setHistoryEnabled(false);
  QVERIFY(page->historyBaseName(terminal).isEmpty());
  terminal->writeInput("echo after-$((3+3))\n");
  QVERIFY(waitForText(terminal, "after-6"));
  QTest::qWait(300);
  QVERIFY(!readFile(base + ".log").contains("after-6"));
  QVERIFY(QFile::exists(base + ".log"));
}

void FeaturesTest::historySearchWindowShowsMatches(){
  QString historyDirectory = directory->path() + "/history";
  settings->setHistoryDirectory(historyDirectory);
  //The directory does not exist at this time.
  HistorySearchDialog empty(settings, "anything");
  QCOMPARE(empty.resultCount(), 0);

  writeFile(historyDirectory + "/20260101-100000-apollo-w1-t1-p1.log", "old \x1b[32mgreen needle\x1b[0m line\r\nother\r\n");
  writeFile(historyDirectory + "/20260202-100000-apollo-w1-t1-p1.log", "new needle line\r\n");
  writeFile(historyDirectory + "/20260202-100000-apollo-w1-t1-p1.commands", "2026-02-02T10:00:00\tq5@apollo\t/tmp\tgrep needle file\n");
  HistorySearchDialog dialog(settings, "needle");
  QCOMPARE(dialog.resultCount(), 3);
  QTreeWidget *results = dialog.findChild<QTreeWidget*>();
  //The newest files come first, and the results contain no codes.
  QVERIFY(results->topLevelItem(0)->text(0).startsWith("20260202"));
  QCOMPARE(results->topLevelItem(2)->text(0), QString("20260101-100000-apollo-w1-t1-p1.log"));
  QCOMPARE(results->topLevelItem(2)->text(1), QString("1"));
  QCOMPARE(results->topLevelItem(2)->text(2), QString("old green needle line"));
  //Search for a different text.
  dialog.findChild<QLineEdit*>()->setText("other");
  dialog.search();
  QCOMPARE(dialog.resultCount(), 1);
}

// --- Split views ---
void FeaturesTest::activeSplitIsMarked(){
  TabPage page(settings, QDir::tempPath());
  page.resize(900, 400);
  page.show();
  TerminalWidget *first = page.currentTerminal();
  QRgb markColor = first->terminalOptions().selectionBackground.rgb();
  QRgb background = first->terminalOptions().background.rgb();
  //A marker is not necessary when there is only one terminal.
  QCOMPARE(first->grab().toImage().pixelColor(20, 0).rgb(), background);
  TerminalWidget *second = page.split(Qt::Horizontal);
  //The new terminal is the active terminal.
  QCOMPARE(second->grab().toImage().pixelColor(20, 0).rgb(), markColor);
  QCOMPARE(first->grab().toImage().pixelColor(20, 0).rgb(), background);
  page.focusNeighbor(-1, 0);
  QCOMPARE(page.currentTerminal(), first);
  QCOMPARE(first->grab().toImage().pixelColor(20, 0).rgb(), markColor);
  QCOMPARE(second->grab().toImage().pixelColor(20, 0).rgb(), background);
  //There is only one terminal again. Then there is no marker.
  page.closeTerminal(second);
  QCOMPARE(first->grab().toImage().pixelColor(20, 0).rgb(), background);
}

QTEST_MAIN(FeaturesTest)
#include "FeaturesTest.moc"
