//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include <QtTest>

#include <signal.h>

#include "Pty.h"

class PtyTest : public QObject{
	Q_OBJECT
private slots:
	void outputAndExitCode();
	void inputReachesProgram();
	void startDirectoryIsUsed();
	void sizeIsGivenToProgram();
	void shellOwnsTerminalWhileIdle();
	void terminateEndsProgram();
	void missingProgramFails();

private:
	//This buffer collects all the bytes that the program prints.
	QByteArray output;
	void collectFrom(Pty *pty);
	bool waitForOutput(const QByteArray &text);
};

void PtyTest::collectFrom(Pty *pty){
  output.clear();
  connect(pty, &Pty::dataReceived, this, [this](QByteArray bytes){ output.append(bytes); });
}

bool PtyTest::waitForOutput(const QByteArray &text){
  return QTest::qWaitFor([this, text](){ return output.contains(text); }, 5000);
}

void PtyTest::outputAndExitCode(){
  Pty pty;
  collectFrom(&pty);
  QSignalSpy finishedSpy(&pty, &Pty::finished);
  QVERIFY(pty.start("/bin/sh", QStringList() << "-c" << "printf hello; exit 3", QDir::tempPath(),
      QProcessEnvironment::systemEnvironment(), 24, 80));
  QVERIFY(pty.isRunning());
  QVERIFY(finishedSpy.wait(5000));
  QCOMPARE(finishedSpy.at(0).at(0).toInt(), 3);
  QVERIFY(output.contains("hello"));
  QVERIFY(!pty.isRunning());
}

void PtyTest::inputReachesProgram(){
  Pty pty;
  collectFrom(&pty);
  QSignalSpy finishedSpy(&pty, &Pty::finished);
  QVERIFY(pty.start("/bin/sh", QStringList() << "-c" << "read word; echo got-$word", QDir::tempPath(),
      QProcessEnvironment::systemEnvironment(), 24, 80));
  pty.write("apple\n");
  QVERIFY(waitForOutput("got-apple"));
  QVERIFY(finishedSpy.count() > 0 || finishedSpy.wait(5000));
  QCOMPARE(finishedSpy.at(0).at(0).toInt(), 0);
}

void PtyTest::startDirectoryIsUsed(){
  Pty pty;
  collectFrom(&pty);
  QString directory = QDir(QDir::tempPath()).canonicalPath();
  QVERIFY(pty.start("/bin/sh", QStringList() << "-c" << "pwd -P", directory,
      QProcessEnvironment::systemEnvironment(), 24, 80));
  QVERIFY(waitForOutput(directory.toLocal8Bit()));
}

void PtyTest::sizeIsGivenToProgram(){
  Pty pty;
  collectFrom(&pty);
  QVERIFY(pty.start("/bin/sh", QStringList() << "-c" << "stty size; read word; stty size", QDir::tempPath(),
      QProcessEnvironment::systemEnvironment(), 30, 100));
  QVERIFY(waitForOutput("30 100"));
  pty.resize(40, 120, 0, 0);
  pty.write("go\n");
  QVERIFY(waitForOutput("40 120"));
}

void PtyTest::shellOwnsTerminalWhileIdle(){
  Pty pty;
  collectFrom(&pty);
  QVERIFY(pty.start("/bin/sh", QStringList() << "-c" << "echo ready; read word", QDir::tempPath(),
      QProcessEnvironment::systemEnvironment(), 24, 80));
  QVERIFY(waitForOutput("ready"));
  QVERIFY(pty.processId() > 0);
  QCOMPARE(pty.foregroundProcessGroup(), pty.processId());
}

void PtyTest::terminateEndsProgram(){
  Pty pty;
  collectFrom(&pty);
  QVERIFY(pty.start("/bin/sh", QStringList() << "-c" << "echo ready; sleep 600", QDir::tempPath(),
      QProcessEnvironment::systemEnvironment(), 24, 80));
  QVERIFY(waitForOutput("ready"));
  qint64 pid = pty.processId();
  pty.terminate();
  QVERIFY(!pty.isRunning());
  QVERIFY(::kill(pid, 0) != 0); //The process does not exist after the terminate() call.
}

void PtyTest::missingProgramFails(){
  Pty pty;
  QSignalSpy finishedSpy(&pty, &Pty::finished);
  //The start is successful because the system creates the process. Then the process cannot run the program.
  QVERIFY(pty.start("/nonexistent/program", QStringList(), QDir::tempPath(),
      QProcessEnvironment::systemEnvironment(), 24, 80));
  QVERIFY(finishedSpy.wait(5000));
  QCOMPARE(finishedSpy.at(0).at(0).toInt(), 127);
}

QTEST_GUILESS_MAIN(PtyTest)
#include "PtyTest.moc"
