//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include <QtTest>

#include <QJsonDocument>
#include <QSplitter>

#include "LayoutModel.h"
#include "MainWindow.h"
#include "SessionInfo.h"
#include "SessionManager.h"
#include "SessionStore.h"
#include "Settings.h"
#include "TabPage.h"
#include "TerminalWidget.h"

class SessionRestoreTest : public QObject{
	Q_OBJECT
private slots:
	void init();
	void cleanup();

	void layoutSurvivesJson();
	void damagedDataGivesEmptyLayout();
	void storeWritesPrivateFile();
	void missingFileGivesEmptyLayout();

	void pageExportsItsSplits();
	void pageIsRebuiltFromLayout();
	void missingDirectoryIsKept();
	void missingDirectoryWithSshCommand();

	void sessionComesBackAfterRestart();
	void closingOneOfTwoWindowsForgetsIt();
	void lastWindowIsKept();
	void quitKeepsAllWindows();
	void exitInLastShellLeavesNothing();
	void restoreCanBeSwitchedOff();
	void changesAreSavedByThemselves();
	void sshCommandIsTypedButNotRun();
	void oldSshKeyIsRead();
	void runningProgramIsSavedAndTypedAgain();

private:
	QTemporaryDir *directory;
	Settings *settings;
	QString sessionFile;

	bool waitForShell(TerminalWidget *terminal);
	void closeAllWindows();
	QString canonical(const QString &path);
	//This function gives the directory of the single terminal that a node describes.
	QString savedDirectory(const SplitNode &node);
};

void SessionRestoreTest::init(){
  directory = new QTemporaryDir();
  settings = new Settings(directory->path() + "/test.conf");
  settings->setConfirmClose(false);
  sessionFile = directory->path() + "/session.json";
}

void SessionRestoreTest::cleanup(){
  closeAllWindows();
  delete settings;
  delete directory;
}

bool SessionRestoreTest::waitForShell(TerminalWidget *terminal){
  return QTest::qWaitFor([terminal](){ return terminal->isIdle(); }, 5000);
}

void SessionRestoreTest::closeAllWindows(){
  const QWidgetList windows = QApplication::topLevelWidgets();
  for(QWidget *window : windows){ window->close(); }
  QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  QCoreApplication::processEvents();
}

QString SessionRestoreTest::canonical(const QString &path){
  return QDir(path).canonicalPath();
}

QString SessionRestoreTest::savedDirectory(const SplitNode &node){
  return canonical(node.directory);
}

void SessionRestoreTest::layoutSurvivesJson(){
  SplitNode left;
  left.directory = "/home/user/one";
  SplitNode top;
  top.directory = "/srv/two";
  top.command = "ssh -p 2222 admin@zeus";
  SplitNode bottom;
  bottom.directory = "/tmp";
  SplitNode right;
  right.isTerminal = false;
  right.sideBySide = false;
  right.sizes = QList<int>() << 300 << 200;
  right.children << top << bottom;
  SplitNode root;
  root.isTerminal = false;
  root.sideBySide = true;
  root.sizes = QList<int>() << 400 << 600;
  root.children << left << right;

  TabLayout firstTab;
  firstTab.root = root;
  TabLayout secondTab;
  secondTab.root.directory = "/etc";
  WindowLayout window;
  window.width = 1000;
  window.height = 700;
  window.currentTab = 1;
  window.tabs << firstTab << secondTab;
  SessionLayout layout;
  layout.windows << window << window;

  //The layout goes to text and back. The same conversion occurs when the layout goes through the file.
  QByteArray text = QJsonDocument(layout.toJson()).toJson();
  SessionLayout read = SessionLayout::fromJson(QJsonDocument::fromJson(text).object());
  QCOMPARE(read.windows.count(), 2);
  QCOMPARE(read.windows[0].width, 1000);
  QCOMPARE(read.windows[0].height, 700);
  QCOMPARE(read.windows[0].currentTab, 1);
  QCOMPARE(read.windows[0].tabs.count(), 2);
  SplitNode readRoot = read.windows[0].tabs[0].root;
  QVERIFY(!readRoot.isTerminal);
  QVERIFY(readRoot.sideBySide);
  QCOMPARE(readRoot.sizes, QList<int>() << 400 << 600);
  QCOMPARE(readRoot.terminalCount(), 3);
  QCOMPARE(readRoot.children[0].directory, QString("/home/user/one"));
  QVERIFY(!readRoot.children[1].sideBySide);
  QCOMPARE(readRoot.children[1].children[0].command, QString("ssh -p 2222 admin@zeus"));
  QCOMPARE(readRoot.children[1].children[1].directory, QString("/tmp"));
  QVERIFY(read.windows[0].tabs[1].root.isTerminal);
  QCOMPARE(read.windows[0].tabs[1].root.directory, QString("/etc"));
}

void SessionRestoreTest::damagedDataGivesEmptyLayout(){
  QVERIFY(SessionLayout::fromJson(QJsonObject()).isEmpty());
  //This data is from a file of a newer version of the program.
  QJsonObject newer;
  newer["version"] = 999;
  QVERIFY(SessionLayout::fromJson(newer).isEmpty());
  //A split without children becomes a single terminal. The program removes a window without tabs.
  QJsonObject emptySplit;
  emptySplit["type"] = "split";
  QVERIFY(SplitNode::fromJson(emptySplit).isTerminal);
  QJsonObject windowWithoutTabs = QJsonDocument::fromJson("{\"version\":1,\"windows\":[{\"width\":10,\"tabs\":[]}]}").object();
  QVERIFY(SessionLayout::fromJson(windowWithoutTabs).isEmpty());
}

void SessionRestoreTest::storeWritesPrivateFile(){
  SessionStore store(directory->path() + "/sub/dir/session.json");
  WindowLayout window;
  TabLayout tab;
  tab.root.directory = "/var";
  window.tabs << tab;
  SessionLayout layout;
  layout.windows << window;
  QVERIFY(store.save(layout));
  QFileInfo info(store.filePath());
  QVERIFY(info.exists());
  //Only the owner can read the file and write to the file.
  QCOMPARE(info.permissions() & (QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ReadOther | QFileDevice::WriteOther), QFileDevice::Permissions());
  SessionLayout read = store.load();
  QCOMPARE(read.windows.count(), 1);
  QCOMPARE(read.windows[0].tabs[0].root.directory, QString("/var"));
}

void SessionRestoreTest::missingFileGivesEmptyLayout(){
  QVERIFY(SessionStore(directory->path() + "/nothing-here.json").load().isEmpty());
  QFile garbage(directory->path() + "/garbage.json");
  QVERIFY(garbage.open(QIODevice::WriteOnly));
  garbage.write("this is not json {{{");
  garbage.close();
  QVERIFY(SessionStore(garbage.fileName()).load().isEmpty());
}

void SessionRestoreTest::pageExportsItsSplits(){
  QTemporaryDir first;
  TabPage page(settings, first.path());
  page.resize(900, 500);
  page.show();
  QVERIFY(waitForShell(page.currentTerminal()));
  //The page has one terminal. As a result, the export contains no split.
  SplitNode single = page.exportLayout();
  QVERIFY(single.isTerminal);
  QCOMPARE(savedDirectory(single), canonical(first.path()));

  TerminalWidget *right = page.split(Qt::Horizontal);
  QVERIFY(waitForShell(right));
  right->writeInput("cd /\n");
  QVERIFY(QTest::qWaitFor([right](){
    right->refreshSessionInfo();
    return right->sessionInfo()->localDirectory() == "/";
  }, 5000));
  TerminalWidget *below = page.split(Qt::Vertical);
  QVERIFY(waitForShell(below));
  QTRY_COMPARE(page.exportLayout().terminalCount(), 3);
  SplitNode root = page.exportLayout();
  QVERIFY(!root.isTerminal);
  QVERIFY(root.sideBySide);
  QCOMPARE(root.children.count(), 2);
  QCOMPARE(root.sizes.count(), 2);
  QVERIFY(root.children[0].isTerminal);
  QCOMPARE(savedDirectory(root.children[0]), canonical(first.path()));
  QVERIFY(!root.children[1].isTerminal);
  QVERIFY(!root.children[1].sideBySide);
  QCOMPARE(root.children[1].children.count(), 2);
  //The right terminal changed its directory. The terminal below it started in that directory.
  QTRY_COMPARE(page.exportLayout().children[1].children[0].directory, QString("/"));
  QCOMPARE(page.exportLayout().children[1].children[1].directory, QString("/"));
}

void SessionRestoreTest::pageIsRebuiltFromLayout(){
  QTemporaryDir first;
  QTemporaryDir second;
  SplitNode left;
  left.directory = first.path();
  SplitNode top;
  top.directory = second.path();
  SplitNode bottom;
  bottom.directory = "/";
  SplitNode right;
  right.isTerminal = false;
  right.sideBySide = false;
  right.sizes = QList<int>() << 100 << 300;
  right.children << top << bottom;
  SplitNode root;
  root.isTerminal = false;
  root.sideBySide = true;
  root.sizes = QList<int>() << 300 << 600;
  root.children << left << right;

  TabPage page(settings, root);
  page.resize(900, 400);
  page.show();
  QList<TerminalWidget*> terminals = page.terminals();
  QCOMPARE(terminals.count(), 3);
  QCOMPARE(page.findChildren<QSplitter*>().count(), 2);
  for(TerminalWidget *terminal : terminals){ QVERIFY(waitForShell(terminal)); }

  //The export has the same shape as the layout. The shells are in the saved directories.
  SplitNode exported = page.exportLayout();
  QVERIFY(exported.sideBySide);
  QCOMPARE(savedDirectory(exported.children[0]), canonical(first.path()));
  QVERIFY(!exported.children[1].sideBySide);
  QCOMPARE(savedDirectory(exported.children[1].children[0]), canonical(second.path()));
  QCOMPARE(exported.children[1].children[1].directory, QString("/"));
  //The page keeps the shares of the space. The left side has one third of the width.
  //On the right side, the top terminal has one quarter of the height.
  QTRY_VERIFY(qAbs(exported.sizes[0] * 2 - page.exportLayout().sizes[1]) < 40);
  SplitNode rightNow = page.exportLayout().children[1];
  QVERIFY(qAbs(rightNow.sizes[0] * 3 - rightNow.sizes[1]) < 40);
  //A page that the program built from a layout operates the same as all other pages.
  QVERIFY(page.split(Qt::Horizontal) != nullptr);
  QCOMPARE(page.terminals().count(), 4);

}

void SessionRestoreTest::missingDirectoryIsKept(){
  //The saved directory does not exist at this time. Its name has a space and a quote character.
  QTemporaryDir parent;
  QString missing = parent.path() + "/usb drive/it's here";
  SplitNode gone;
  gone.directory = missing;
  TabPage page(settings, gone);
  page.resize(900, 400);
  page.show();
  TerminalWidget *terminal = page.currentTerminal();
  //The shell is in the home directory. The "cd" command is on the command line and did not run.
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->screenText().contains("it'\\''s here'"); }, 5000));
  QVERIFY(terminal->screenText().contains("cd '" + parent.path() + "/usb drive/"));
  QTest::qWait(400);
  QVERIFY(terminal->isIdle());
  terminal->refreshSessionInfo();
  QCOMPARE(canonical(terminal->sessionInfo()->localDirectory()), canonical(QDir::homePath()));
  //The export keeps the saved directory. As a result, the next start tries the directory again.
  QCOMPARE(page.exportLayout().directory, missing);

  //The directory becomes available. The Enter key runs the command.
  QVERIFY(QDir().mkpath(missing));
  terminal->writeInput("\n");
  QVERIFY(QTest::qWaitFor([this, &page, missing](){ return savedDirectory(page.exportLayout()) == canonical(missing); }, 5000));

  //After the shell goes to a different directory, the page does not keep the first directory.
  terminal->writeInput("cd /\n");
  QVERIFY(QTest::qWaitFor([&page](){ return page.exportLayout().directory == "/"; }, 5000));
  terminal->writeInput("cd\n");
  QVERIFY(QTest::qWaitFor([this, &page](){ return savedDirectory(page.exportLayout()) == canonical(QDir::homePath()); }, 5000));
}

void SessionRestoreTest::missingDirectoryWithSshCommand(){
  //If the terminal also has a saved ssh command, the program types only the ssh command.
  SplitNode gone;
  gone.directory = "/this/directory/does/not/exist";
  gone.command = "echo connected-$((6+6))";
  TabPage page(settings, gone);
  page.resize(900, 400);
  page.show();
  TerminalWidget *terminal = page.currentTerminal();
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->screenText().contains("echo connected-$((6+6))"); }, 5000));
  QVERIFY(!terminal->screenText().contains("cd /this"));
  QCOMPARE(page.exportLayout().directory, QString("/this/directory/does/not/exist"));
}

void SessionRestoreTest::sessionComesBackAfterRestart(){
  QTemporaryDir first;
  QTemporaryDir second;
  {
    SessionManager manager(settings, SessionStore(sessionFile));
    manager.start(first.path());
    QCOMPARE(manager.windows().count(), 1);
    MainWindow *window = manager.windows().first();
    window->resize(1000, 600);
    QVERIFY(waitForShell(window->currentTerminal()));
    //The first tab has two terminals side by side. The second tab has one terminal in another directory.
    window->splitLeftRight();
    QVERIFY(waitForShell(window->currentTerminal()));
    window->newTab();
    QVERIFY(waitForShell(window->currentTerminal()));
    window->currentTerminal()->writeInput(QString("cd %1\n").arg(second.path()).toLocal8Bit());
    //The test opens a second window.
    window->newWindow();
    QCOMPARE(manager.windows().count(), 2);
    QVERIFY(waitForShell(manager.windows().last()->currentTerminal()));
    QTRY_COMPARE(canonical(manager.currentLayout().windows[0].tabs[1].root.directory), canonical(second.path()));
    //The program stops while all its windows are open.
    manager.quit();
    QCOMPARE(manager.windows().count(), 0);
  }
  closeAllWindows();

  //This block is the next start of the program.
  SessionManager manager(settings, SessionStore(sessionFile));
  manager.start(QDir::homePath());
  QCOMPARE(manager.windows().count(), 2);
  MainWindow *window = manager.windows().first();
  QCOMPARE(window->size(), QSize(1000, 600));
  QCOMPARE(window->tabCount(), 2);
  QCOMPARE(window->currentPage(), window->pageAt(1));
  QCOMPARE(window->pageAt(0)->terminals().count(), 2);
  QCOMPARE(window->pageAt(1)->terminals().count(), 1);
  QCOMPARE(manager.windows().last()->tabCount(), 1);
  //The shells run in the saved directories.
  const QList<TerminalWidget*> firstTabTerminals = window->pageAt(0)->terminals();
  for(TerminalWidget *terminal : firstTabTerminals){
    QVERIFY(waitForShell(terminal));
    terminal->refreshSessionInfo();
    QCOMPARE(canonical(terminal->sessionInfo()->localDirectory()), canonical(first.path()));
  }
  TerminalWidget *moved = window->pageAt(1)->currentTerminal();
  QVERIFY(waitForShell(moved));
  moved->refreshSessionInfo();
  QCOMPARE(canonical(moved->sessionInfo()->localDirectory()), canonical(second.path()));
}

void SessionRestoreTest::closingOneOfTwoWindowsForgetsIt(){
  SessionManager manager(settings, SessionStore(sessionFile));
  manager.start(QDir::tempPath());
  MainWindow *first = manager.windows().first();
  first->newTab();
  MainWindow *second = manager.openWindow(QDir::tempPath());
  QCOMPARE(manager.windows().count(), 2);
  first->close();
  QCOMPARE(manager.windows().count(), 1);
  QCOMPARE(manager.windows().first(), second);
  //The manager saves the session immediately. The file contains only the window that is still open.
  SessionLayout saved = SessionStore(sessionFile).load();
  QCOMPARE(saved.windows.count(), 1);
  QCOMPARE(saved.windows[0].tabs.count(), 1);
}

void SessionRestoreTest::lastWindowIsKept(){
  SessionManager manager(settings, SessionStore(sessionFile));
  manager.start(QDir::tempPath());
  MainWindow *window = manager.windows().first();
  window->newTab();
  window->splitTopBottom();
  //The user closes the only window. This stops the program.
  window->close();
  QCOMPARE(manager.windows().count(), 0);
  SessionLayout saved = SessionStore(sessionFile).load();
  QCOMPARE(saved.windows.count(), 1);
  QCOMPARE(saved.windows[0].tabs.count(), 2);
  QCOMPARE(saved.windows[0].tabs[1].root.terminalCount(), 2);
  //The program must not write over the saved file while Qt removes the parts of the window.
  closeAllWindows();
  QTest::qWait(1200);
  QCOMPARE(SessionStore(sessionFile).load().windows.count(), 1);
}

void SessionRestoreTest::quitKeepsAllWindows(){
  SessionManager manager(settings, SessionStore(sessionFile));
  manager.start(QDir::tempPath());
  manager.openWindow(QDir::tempPath());
  manager.openWindow(QDir::tempPath());
  QCOMPARE(manager.windows().count(), 3);
  manager.quit();
  QCOMPARE(manager.windows().count(), 0);
  QCOMPARE(SessionStore(sessionFile).load().windows.count(), 3);
}

void SessionRestoreTest::exitInLastShellLeavesNothing(){
  SessionManager manager(settings, SessionStore(sessionFile));
  manager.start(QDir::tempPath());
  MainWindow *window = manager.windows().first();
  QPointer<MainWindow> guard(window);
  manager.saveNow();
  QCOMPARE(SessionStore(sessionFile).load().windows.count(), 1);
  QVERIFY(waitForShell(window->currentTerminal()));
  window->currentTerminal()->writeInput("exit\n");
  QTRY_VERIFY(guard.isNull());
  //The user stopped the shell. As a result, there is no session to restore.
  QVERIFY(SessionStore(sessionFile).load().isEmpty());
}

void SessionRestoreTest::restoreCanBeSwitchedOff(){
  {
    SessionManager manager(settings, SessionStore(sessionFile));
    manager.start(QDir::tempPath());
    manager.windows().first()->newTab();
    manager.openWindow(QDir::tempPath());
    manager.quit();
  }
  closeAllWindows();
  QCOMPARE(SessionStore(sessionFile).load().windows.count(), 2);

  settings->setRestoreSession(false);
  SessionManager manager(settings, SessionStore(sessionFile));
  manager.start(QDir::tempPath());
  //The manager opens one default window. The manager does not change the saved file.
  QCOMPARE(manager.windows().count(), 1);
  QCOMPARE(manager.windows().first()->tabCount(), 1);
  manager.saveNow();
  manager.quit();
  QCOMPARE(SessionStore(sessionFile).load().windows.count(), 2);
}

void SessionRestoreTest::changesAreSavedByThemselves(){
  SessionManager manager(settings, SessionStore(sessionFile));
  manager.start(QDir::tempPath());
  MainWindow *window = manager.windows().first();
  //The test does not call a save function. The manager writes the file approximately one second after a change.
  QTRY_COMPARE_WITH_TIMEOUT(SessionStore(sessionFile).load().windows.count(), 1, 5000);
  window->newTab();
  QTRY_COMPARE_WITH_TIMEOUT(SessionStore(sessionFile).load().windows[0].tabs.count(), 2, 5000);
  window->splitLeftRight();
  QTRY_COMPARE_WITH_TIMEOUT(SessionStore(sessionFile).load().windows[0].tabs[1].root.terminalCount(), 2, 5000);
  QVERIFY(waitForShell(window->currentTerminal()));
  window->currentTerminal()->writeInput("cd /\n");
  QTRY_COMPARE_WITH_TIMEOUT(SessionStore(sessionFile).load().windows[0].tabs[1].root.children[1].directory, QString("/"), 5000);
}

void SessionRestoreTest::sshCommandIsTypedButNotRun(){
  //This layout is a saved terminal that was in an ssh session. A replacement command is in the place
  //of the ssh command. If the shell runs the replacement command, the command prints a marker.
  WindowLayout windowLayout;
  TabLayout tab;
  tab.root.directory = QDir::tempPath();
  tab.root.command = "echo connected-$((6+6))";
  windowLayout.tabs << tab;
  SessionLayout layout;
  layout.windows << windowLayout;
  QVERIFY(SessionStore(sessionFile).save(layout));

  SessionManager manager(settings, SessionStore(sessionFile));
  manager.start(QDir::homePath());
  TerminalWidget *terminal = manager.windows().first()->currentTerminal();
  //The terminal has a local shell in the saved directory. The command is on the command line of the shell.
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->screenText().contains("echo connected-$((6+6))"); }, 5000));
  QTest::qWait(400);
  QVERIFY(!terminal->screenText().contains("connected-12"));
  QVERIFY(terminal->isIdle());
  terminal->refreshSessionInfo();
  QCOMPARE(canonical(terminal->sessionInfo()->localDirectory()), canonical(QDir::tempPath()));
  //The Enter key runs the command and starts the connection.
  terminal->writeInput("\n");
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->screenText().contains("connected-12"); }, 5000));
}

void SessionRestoreTest::oldSshKeyIsRead(){
  //Older versions of the program saved an ssh command with the key "ssh".
  QJsonObject oldObject;
  oldObject["type"] = "terminal";
  oldObject["directory"] = "/tmp";
  oldObject["ssh"] = "ssh admin@zeus";
  QCOMPARE(SplitNode::fromJson(oldObject).command, QString("ssh admin@zeus"));

  SplitNode node;
  node.directory = "/tmp";
  node.command = "top -d 5";
  QJsonObject newObject = node.toJson();
  QCOMPARE(newObject["command"].toString(), QString("top -d 5"));
  QVERIFY(!newObject.contains("ssh"));
  QCOMPARE(SplitNode::fromJson(newObject).command, QString("top -d 5"));
}

void SessionRestoreTest::runningProgramIsSavedAndTypedAgain(){
  QTemporaryDir work;
  SplitNode start;
  start.directory = work.path();
  SplitNode saved;
  {
    TabPage page(settings, start);
    page.resize(900, 400);
    page.show();
    TerminalWidget *terminal = page.currentTerminal();
    QVERIFY(waitForShell(terminal));
    //The shell waits for a command. The page saves no command.
    QVERIFY(page.exportLayout().command.isEmpty());
    //This program stays in operation, as "top" does.
    terminal->writeInput("sleep 300\n");
    QVERIFY(QTest::qWaitFor([&page](){ return !page.exportLayout().command.isEmpty(); }, 5000));
    saved = page.exportLayout();
    QCOMPARE(saved.command, QString("sleep 300"));
    QCOMPARE(savedDirectory(saved), canonical(work.path()));
  }

  //The next start: the command is on the command line of a new shell. The shell did not run the command.
  TabPage page(settings, saved);
  page.resize(900, 400);
  page.show();
  TerminalWidget *terminal = page.currentTerminal();
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->screenText().contains("sleep 300"); }, 5000));
  QTest::qWait(400);
  QVERIFY(terminal->isIdle());
  QVERIFY(page.exportLayout().command.isEmpty());
  QCOMPARE(savedDirectory(page.exportLayout()), canonical(work.path()));
}

QTEST_MAIN(SessionRestoreTest)
#include "SessionRestoreTest.moc"
