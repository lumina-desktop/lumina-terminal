//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include <QtTest>

#include <pwd.h>
#include <unistd.h>

#include "ProcessInfo.h"
#include "SessionInfo.h"

class SessionInfoTest : public QObject{
	Q_OBJECT
private slots:
	void ownProcessCanBeRead();
	void missingProcessIsInvalid();
	void sshArguments_data();
	void sshArguments();
	void promptReading_data();
	void promptReading();
	void argumentQuoting();
	void hostComparison();
	void localShell();
	void localRootProgram();
	void sshFromCommandLine();
	void sshAsRootUser();
	void commandLineForRestart();
	void runningCommandOfForegroundProgram();
	void rootOverSshFromPrompt();
	void promptIsRememberedWhileCommandRuns();
	void promptIsIgnoredAtLocalShell();
	void shellIntegrationWins();
	void shellIntegrationOverSsh();
	void staleIntegrationIsDropped();
	void rootPromptBeatsStaleIntegration();
	void changedSignalOnlyOnChange();
	void titleGivesDirectoryOfRootShell();
	void titleIsIgnoredAtLocalShell();
	void otherTitlesKeepWhatIsKnown();
	void promptPositions();
	void hostHueIsStableAndNeverRed();

private:
	ProcessDetails makeProcess(qint64 processId, const QString &user, qint64 userId, const QStringList &arguments, const QString &directory);
};

ProcessDetails SessionInfoTest::makeProcess(qint64 processId, const QString &user, qint64 userId, const QStringList &arguments, const QString &directory){
  ProcessDetails details;
  details.valid = true;
  details.processId = processId;
  details.userName = user;
  details.userId = userId;
  details.arguments = arguments;
  details.programName = arguments.first().section('/', -1);
  details.workingDirectory = directory;
  return details;
}

void SessionInfoTest::ownProcessCanBeRead(){
  ProcessDetails details = ProcessInfo::details(getpid());
  QVERIFY(details.valid);
  QCOMPARE(details.userId, qint64(geteuid()));
  QVERIFY(!details.userName.isEmpty());
  QCOMPARE(details.programName, QString("SessionInfoTest"));
  QCOMPARE(QDir(details.workingDirectory).canonicalPath(), QDir::current().canonicalPath());
  QVERIFY(details.arguments.length() >= 1);
}

void SessionInfoTest::missingProcessIsInvalid(){
  QVERIFY(!ProcessInfo::details(-1).valid);
  QVERIFY(!ProcessInfo::details(0).valid);
  //A process id is never as large as this number.
  QVERIFY(!ProcessInfo::details(2000000000).valid);
}

void SessionInfoTest::sshArguments_data(){
  QTest::addColumn<QStringList>("arguments");
  QTest::addColumn<bool>("valid");
  QTest::addColumn<QString>("user");
  QTest::addColumn<QString>("host");
  QTest::newRow("host only") << (QStringList() << "ssh" << "server") << true << "" << "server";
  QTest::newRow("user and host") << (QStringList() << "ssh" << "admin@server.example.org") << true << "admin" << "server.example.org";
  QTest::newRow("port option") << (QStringList() << "ssh" << "-p" << "2222" << "admin@server") << true << "admin" << "server";
  QTest::newRow("joined port option") << (QStringList() << "ssh" << "-p2222" << "server") << true << "" << "server";
  QTest::newRow("login option") << (QStringList() << "ssh" << "-l" << "root" << "server") << true << "root" << "server";
  QTest::newRow("combined flags") << (QStringList() << "ssh" << "-vAp" << "22" << "server") << true << "" << "server";
  QTest::newRow("identity and options") << (QStringList() << "/usr/bin/ssh" << "-i" << "key file" << "-o" << "Port=22" << "me@box") << true << "me" << "box";
  QTest::newRow("remote command") << (QStringList() << "ssh" << "server" << "ls" << "-l") << true << "" << "server";
  QTest::newRow("url") << (QStringList() << "ssh" << "ssh://admin@server:2222") << true << "admin" << "server";
  QTest::newRow("no destination") << (QStringList() << "ssh" << "-V") << false << "" << "";
}

void SessionInfoTest::sshArguments(){
  QFETCH(QStringList, arguments);
  QFETCH(bool, valid);
  QFETCH(QString, user);
  QFETCH(QString, host);
  QString foundUser;
  QString foundHost;
  QCOMPARE(SessionInfo::parseSshArguments(arguments, foundUser, foundHost), valid);
  QCOMPARE(foundUser, user);
  QCOMPARE(foundHost, host);
}

void SessionInfoTest::promptReading_data(){
  QTest::addColumn<QString>("line");
  QTest::addColumn<bool>("valid");
  QTest::addColumn<QString>("user");
  QTest::addColumn<QString>("host");
  QTest::addColumn<bool>("root");
  QTest::newRow("bracket prompt") << "[q5@apollo git]$ " << true << "q5" << "apollo" << false;
  QTest::newRow("bracket root") << "[root@apollo ~]# " << true << "root" << "apollo" << true;
  QTest::newRow("debian prompt") << "admin@web-01:~/src$ ls -l" << true << "admin" << "web-01" << false;
  QTest::newRow("debian root") << "root@web-01:/etc# " << true << "root" << "web-01" << true;
  QTest::newRow("freebsd root") << "root@beastie:~ # " << true << "root" << "beastie" << true;
  QTest::newRow("csh user") << "joe@beastie:/usr/ports % make" << true << "joe" << "beastie" << false;
  QTest::newRow("typed text after prompt") << "[q5@apollo ~]$ echo '# not root'" << true << "q5" << "apollo" << false;
  QTest::newRow("plain output") << "total 42" << false << "" << "" << false;
  QTest::newRow("no user") << "apollo% " << false << "" << "" << false;
  QTest::newRow("empty") << "" << false << "" << "" << false;
  QTest::newRow("mail address in text") << "Send mail to joe@example.org" << false << "" << "" << false;
}

void SessionInfoTest::promptReading(){
  QFETCH(QString, line);
  QFETCH(bool, valid);
  QFETCH(QString, user);
  QFETCH(QString, host);
  QFETCH(bool, root);
  QString foundUser;
  QString foundHost;
  bool foundRoot = false;
  QCOMPARE(SessionInfo::readPrompt(line, foundUser, foundHost, foundRoot), valid);
  if(valid){
    QCOMPARE(foundUser, user);
    QCOMPARE(foundHost, host);
    QCOMPARE(foundRoot, root);
  }
}

void SessionInfoTest::argumentQuoting(){
  QCOMPARE(SessionInfo::quoteArguments(QStringList() << "ssh" << "-p" << "22" << "me@host"), QString("ssh -p 22 me@host"));
  QCOMPARE(SessionInfo::quoteArguments(QStringList() << "ssh" << "-i" << "my key"), QString("ssh -i 'my key'"));
  QCOMPARE(SessionInfo::quoteArguments(QStringList() << "echo" << "it's"), QString("echo 'it'\\''s'"));
}

void SessionInfoTest::hostComparison(){
  QVERIFY(SessionInfo::sameHost("apollo", "apollo"));
  QVERIFY(SessionInfo::sameHost("apollo", "Apollo.example.org"));
  QVERIFY(!SessionInfo::sameHost("apollo", "zeus"));
  QVERIFY(!SessionInfo::sameHost("192.168.1.5", "192.168.1.6"));
  QVERIFY(SessionInfo::sameHost("192.168.1.5", "192.168.1.5"));
}

void SessionInfoTest::localShell(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5/git");
  session.update(shell, shell, "[q5@apollo git]$ ");
  QCOMPARE(session.user(), QString("q5"));
  QCOMPARE(session.host(), QString("apollo"));
  QCOMPARE(session.workingDirectory(), QString("/home/q5/git"));
  QCOMPARE(session.localDirectory(), QString("/home/q5/git"));
  QVERIFY(!session.isRoot());
  QVERIFY(!session.isRemote());
  QVERIFY(session.sshCommand().isEmpty());
  QVERIFY(!session.hasShellIntegration());
}

void SessionInfoTest::localRootProgram(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5");
  //The program cannot read the directory of a root process. The session uses the directory of the shell.
  ProcessDetails sudo = makeProcess(200, "root", 0, QStringList() << "sudo" << "-i", "");
  session.update(shell, sudo, "[root@apollo ~]# ");
  QVERIFY(session.isRoot());
  QVERIFY(!session.isRemote());
  QCOMPARE(session.user(), QString("root"));
  QCOMPARE(session.localDirectory(), QString("/home/q5"));
  //The shell is the foreground process again.
  session.update(shell, shell, "[q5@apollo ~]$ ");
  QVERIFY(!session.isRoot());
  QCOMPARE(session.user(), QString("q5"));
}

void SessionInfoTest::sshFromCommandLine(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5/work");
  ProcessDetails ssh = makeProcess(200, "q5", 1000, QStringList() << "ssh" << "-p" << "2222" << "admin@zeus", "/home/q5/work");
  //The remote host did not print a prompt before this update.
  session.update(shell, ssh, "Last login: Mon");
  QVERIFY(session.isRemote());
  QVERIFY(!session.isRoot());
  QCOMPARE(session.user(), QString("admin"));
  QCOMPARE(session.host(), QString("zeus"));
  QCOMPARE(session.sshCommand(), QString("ssh -p 2222 admin@zeus"));
  //The session does not know the directory on the remote host. The session keeps the local directory for a restart.
  QVERIFY(session.workingDirectory().isEmpty());
  QCOMPARE(session.localDirectory(), QString("/home/q5/work"));
}

void SessionInfoTest::commandLineForRestart(){
  QCOMPARE(SessionInfo::commandLine(QStringList() << "top"), QString("top"));
  QCOMPARE(SessionInfo::commandLine(QStringList() << "vim" << "my notes.txt"), QString("vim 'my notes.txt'"));
  QCOMPARE(SessionInfo::commandLine(QStringList() << "/usr/bin/watch" << "-n" << "1" << "date"), QString("/usr/bin/watch -n 1 date"));
  //An empty argument stays an argument.
  QCOMPARE(SessionInfo::commandLine(QStringList() << "grep" << "" << "file"), QString("grep '' file"));
  //The process has no arguments that the program can read.
  QVERIFY(SessionInfo::commandLine(QStringList()).isEmpty());
  //A login shell.
  QVERIFY(SessionInfo::commandLine(QStringList() << "-bash").isEmpty());
  //The shell runs the text when the terminal types a new line. A tab starts the completion of the shell.
  QVERIFY(SessionInfo::commandLine(QStringList() << "sh" << "-c" << "echo one\necho two").isEmpty());
  QVERIFY(SessionInfo::commandLine(QStringList() << "echo" << "one\ttwo").isEmpty());
}

void SessionInfoTest::runningCommandOfForegroundProgram(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5/work");
  session.update(shell, shell, "[q5@apollo work]$ ");
  QVERIFY(session.runningCommand().isEmpty());

  QSignalSpy spy(&session, &SessionInfo::changed);
  ProcessDetails top = makeProcess(200, "q5", 1000, QStringList() << "top" << "-d" << "5", "/home/q5/work");
  session.update(shell, top, "top - 10:00:00 up 1 day");
  QCOMPARE(session.runningCommand(), QString("top -d 5"));
  QVERIFY(session.sshCommand().isEmpty());
  QVERIFY(!session.isRemote());
  QCOMPARE(session.localDirectory(), QString("/home/q5/work"));
  QCOMPARE(spy.count(), 1);

  //An ssh program is also a running command.
  ProcessDetails ssh = makeProcess(300, "q5", 1000, QStringList() << "ssh" << "admin@zeus", "/home/q5/work");
  session.update(shell, ssh, "");
  QCOMPARE(session.runningCommand(), QString("ssh admin@zeus"));
  QCOMPARE(session.sshCommand(), QString("ssh admin@zeus"));

  //The program stopped. The shell waits for a command.
  session.update(shell, shell, "[q5@apollo work]$ ");
  QVERIFY(session.runningCommand().isEmpty());

  //The program cannot read the foreground process. The session uses the shell.
  session.update(shell, ProcessDetails(), "");
  QVERIFY(session.runningCommand().isEmpty());
}

void SessionInfoTest::sshAsRootUser(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5");
  ProcessDetails ssh = makeProcess(200, "q5", 1000, QStringList() << "ssh" << "root@zeus", "/home/q5");
  session.update(shell, ssh, "");
  QVERIFY(session.isRoot());
  QVERIFY(session.isRemote());
  //On the remote host, root changes to a normal user. The prompt shows this change.
  session.update(shell, ssh, "joe@zeus:~$ ");
  QVERIFY(!session.isRoot());
  QCOMPARE(session.user(), QString("joe"));
}

void SessionInfoTest::rootOverSshFromPrompt(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5");
  ProcessDetails ssh = makeProcess(200, "q5", 1000, QStringList() << "ssh" << "admin@zeus", "/home/q5");
  session.update(shell, ssh, "admin@zeus:~$ ");
  QVERIFY(!session.isRoot());
  //The user runs "sudo -i" on the remote host. Only the prompt shows this change.
  session.update(shell, ssh, "root@zeus:~# ");
  QVERIFY(session.isRoot());
  QVERIFY(session.isRemote());
  QCOMPARE(session.user(), QString("root"));
  QCOMPARE(session.host(), QString("zeus"));
}

void SessionInfoTest::promptIsRememberedWhileCommandRuns(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5");
  ProcessDetails ssh = makeProcess(200, "q5", 1000, QStringList() << "ssh" << "admin@zeus", "/home/q5");
  session.update(shell, ssh, "root@zeus:~# ");
  QVERIFY(session.isRoot());
  //A command prints output. The cursor line is not a prompt. The session still reports the terminal as root.
  session.update(shell, ssh, "Nov 29 00:10:01 zeus cron[123]: job started");
  QVERIFY(session.isRoot());
  QCOMPARE(session.user(), QString("root"));
  //ssh stopped. The session keeps no data from the ssh connection.
  session.update(shell, shell, "[q5@apollo ~]$ ");
  QVERIFY(!session.isRoot());
  QVERIFY(!session.isRemote());
  QCOMPARE(session.host(), QString("apollo"));
}

void SessionInfoTest::promptIsIgnoredAtLocalShell(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5");
  //A local command printed this text. The text has the format of a root prompt on another host.
  session.update(shell, shell, "root@zeus:~# ");
  QVERIFY(!session.isRoot());
  QVERIFY(!session.isRemote());
  QCOMPARE(session.user(), QString("q5"));
}

void SessionInfoTest::shellIntegrationWins(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5/link");
  session.handleOsc(1337, "RemoteHost=q5@apollo.example.org", 100);
  session.handleOsc(1337, "CurrentDir=/data/real", 100);
  session.update(shell, shell, "");
  QVERIFY(session.hasShellIntegration());
  QVERIFY(!session.isRemote());
  QCOMPARE(session.user(), QString("q5"));
  QCOMPARE(session.workingDirectory(), QString("/data/real"));
  QCOMPARE(session.localDirectory(), QString("/home/q5/link"));
  //OSC 7 gives the host and the directory. The sequence encodes special characters.
  session.handleOsc(7, "file://apollo/data/with%20space", 100);
  session.update(shell, shell, "");
  QCOMPARE(session.workingDirectory(), QString("/data/with space"));
}

void SessionInfoTest::shellIntegrationOverSsh(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5");
  ProcessDetails ssh = makeProcess(200, "q5", 1000, QStringList() << "ssh" << "alias-from-config", "/home/q5");
  session.handleOsc(1337, "RemoteHost=root@zeus.example.org", 200);
  session.handleOsc(1337, "CurrentDir=/var/log", 200);
  session.update(shell, ssh, "#");
  QVERIFY(session.hasShellIntegration());
  QVERIFY(session.isRemote());
  QVERIFY(session.isRoot());
  QCOMPARE(session.host(), QString("zeus.example.org"));
  QCOMPARE(session.workingDirectory(), QString("/var/log"));
  QCOMPARE(session.sshCommand(), QString("ssh alias-from-config"));
}

void SessionInfoTest::staleIntegrationIsDropped(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5");
  ProcessDetails ssh = makeProcess(200, "q5", 1000, QStringList() << "ssh" << "zeus", "/home/q5");
  //The local shell reported its session. Then the user started ssh to a host without integration.
  session.handleOsc(1337, "RemoteHost=q5@apollo", 100);
  session.handleOsc(1337, "CurrentDir=/home/q5", 100);
  session.update(shell, shell, "");
  QVERIFY(session.hasShellIntegration());
  session.update(shell, ssh, "joe@zeus:~$ ");
  QVERIFY(!session.hasShellIntegration());
  QVERIFY(session.isRemote());
  QCOMPARE(session.user(), QString("joe"));
  QCOMPARE(session.host(), QString("zeus"));
}

void SessionInfoTest::rootPromptBeatsStaleIntegration(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5");
  ProcessDetails ssh = makeProcess(200, "q5", 1000, QStringList() << "ssh" << "zeus", "/home/q5");
  //The remote shell has integration and reports a normal user.
  session.handleOsc(1337, "RemoteHost=joe@zeus", 200);
  session.update(shell, ssh, "joe@zeus:~$ ");
  QVERIFY(!session.isRoot());
  //Then the remote shell starts a root shell without integration. No new report arrives, but the prompt changes.
  session.update(shell, ssh, "root@zeus:~# ");
  QVERIFY(session.isRoot());
}

void SessionInfoTest::changedSignalOnlyOnChange(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  QSignalSpy spy(&session, &SessionInfo::changed);
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5");
  session.update(shell, shell, "");
  QCOMPARE(spy.count(), 1);
  session.update(shell, shell, "other text on the line");
  QCOMPARE(spy.count(), 1);
  shell.workingDirectory = "/tmp";
  session.update(shell, shell, "");
  QCOMPARE(spy.count(), 2);
}

void SessionInfoTest::titleGivesDirectoryOfRootShell(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5/project");
  //The foreground process is "sudo -s". The program cannot read the directory of the root shell.
  ProcessDetails sudo = makeProcess(200, "root", 0, QStringList() << "sudo" << "-s", "");
  session.update(shell, sudo, "[root@apollo project]# ");
  QVERIFY(session.isRoot());
  //An empty directory is better than the old directory of the local shell.
  QVERIFY(session.workingDirectory().isEmpty());
  QCOMPARE(session.localDirectory(), QString("/home/q5/project"));

  //The root shell sets the window title before each prompt.
  session.handleTitle("root@apollo:/mnt/data/src", 200);
  session.update(shell, sudo, "[root@apollo src]# ");
  QCOMPARE(session.workingDirectory(), QString("/mnt/data/src"));
  QCOMPARE(session.user(), QString("root"));
  QVERIFY(!session.isRemote());

  //"~" is the home directory of that user.
  struct passwd *rootEntry = getpwnam("root");
  QVERIFY(rootEntry != nullptr);
  session.handleTitle("root@apollo:~/.config", 200);
  session.update(shell, sudo, "[root@apollo .config]# ");
  QCOMPARE(session.workingDirectory(), QString::fromLocal8Bit(rootEntry->pw_dir) + "/.config");

  //On another host, the program cannot find the directory for "~". The session keeps "~" unchanged.
  ProcessDetails ssh = makeProcess(300, "q5", 1000, QStringList() << "ssh" << "zeus", "/home/q5");
  session.handleTitle("joe@zeus: ~/work", 300);
  session.update(shell, ssh, "joe@zeus:~/work$ ");
  QVERIFY(session.isRemote());
  QCOMPARE(session.workingDirectory(), QString("~/work"));
  QCOMPARE(session.user(), QString("joe"));
}

void SessionInfoTest::titleIsIgnoredAtLocalShell(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5");
  //At the local shell, the session uses the data of the process. The session ignores all title text.
  session.handleTitle("root@zeus:/etc", 100);
  session.update(shell, shell, "");
  QVERIFY(!session.isRoot());
  QVERIFY(!session.isRemote());
  QCOMPARE(session.workingDirectory(), QString("/home/q5"));
}

void SessionInfoTest::otherTitlesKeepWhatIsKnown(){
  SessionInfo session;
  session.setLocalHostName("apollo");
  ProcessDetails shell = makeProcess(100, "q5", 1000, QStringList() << "/bin/bash", "/home/q5");
  ProcessDetails sudo = makeProcess(200, "root", 0, QStringList() << "sudo" << "-s", "");
  session.handleTitle("root@apollo:/etc", 200);
  session.update(shell, sudo, "");
  QCOMPARE(session.workingDirectory(), QString("/etc"));
  //An editor shows the name of its file in the title.
  session.handleTitle("hosts - VIM", 200);
  session.update(shell, sudo, "");
  QCOMPARE(session.workingDirectory(), QString("/etc"));
  //sudo stopped. The session does not use the title from sudo after that.
  session.update(shell, shell, "");
  QCOMPARE(session.workingDirectory(), QString("/home/q5"));
  QVERIFY(!session.isRoot());
}

void SessionInfoTest::promptPositions(){
  PromptMatch match = SessionInfo::matchPrompt("[root@apollo src]# ls");
  QVERIFY(match.valid);
  QVERIFY(match.root);
  QCOMPARE(match.userStart, 1);
  QCOMPARE(match.user, QString("root"));
  QCOMPARE(match.hostStart, 6);
  QCOMPARE(match.host, QString("apollo"));
  QCOMPARE(match.markPosition, 17);
  QVERIFY(!SessionInfo::matchPrompt("no prompt here").valid);
  //The integration script adds the git branch after the directory. The next lines test this branch.
  QVERIFY(match.branch.isEmpty());
  match = SessionInfo::matchPrompt("[q5@apollo webzfs (0.90)]$ git status");
  QVERIFY(match.valid);
  QCOMPARE(match.branch, QString("0.90"));
  QCOMPARE(match.branchStart, 19);
  match = SessionInfo::matchPrompt("joe@zeus:~/src (fix/issue-12)$ ");
  QCOMPARE(match.branch, QString("fix/issue-12"));
  //Brackets in the command are not a branch.
  QVERIFY(SessionInfo::matchPrompt("[q5@apollo src]$ echo (main)").branch.isEmpty());
}

void SessionInfoTest::hostHueIsStableAndNeverRed(){
  //These values are fixed. A host must keep its color in each version of the program.
  QCOMPARE(SessionInfo::hostHue("zeus"), SessionInfo::hostHue("ZEUS"));
  QCOMPARE(SessionInfo::hostHue("zeus"), SessionInfo::hostHue("zeus"));
  QVERIFY(SessionInfo::hostHue("zeus") != SessionInfo::hostHue("hera"));
  const QStringList names = QStringList() << "zeus" << "hera" << "apollo" << "web-01" << "web-02" << "db.example.org" << "a" << "";
  for(const QString &name : names){
    int hue = SessionInfo::hostHue(name);
    QVERIFY(hue >= 30 && hue < 330);
  }
}

QTEST_GUILESS_MAIN(SessionInfoTest)
#include "SessionInfoTest.moc"
