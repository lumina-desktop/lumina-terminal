//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "Pty.h"

#include <QDir>
#include <QFile>
#include <QVector>

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

//Each system declares forkpty() in a different header.
#if defined(__FreeBSD__) || defined(__DragonFly__)
#include <libutil.h>
#elif defined(__NetBSD__) || defined(__OpenBSD__) || defined(__APPLE__)
#include <util.h>
#else
#include <pty.h>
#endif

Pty::Pty(QObject *parent) : QObject(parent){
  masterFd = -1;
  childPid = -1;
  readNotifier = nullptr;
  writeNotifier = nullptr;
  //The shell can stop while a background program still holds the terminal open.
  //In that condition, no end-of-file arrives. For this reason, a slow timer also examines the child.
  exitTimer = new QTimer(this);
  exitTimer->setInterval(500);
  connect(exitTimer, &QTimer::timeout, this, &Pty::checkChildExit);
}

Pty::~Pty(){
  terminate();
}

bool Pty::start(const QString &program, const QStringList &arguments, const QString &directory,
		const QProcessEnvironment &environment, int rows, int columns){
  if(childPid > 0){ return false; } //The program is already in operation.

  //This function prepares all the data for the child before fork().
  //Between fork() and execve(), use only simple system calls.
  QByteArray programBytes = QFile::encodeName(program);
  QList<QByteArray> argumentBytes;
  argumentBytes << programBytes;
  for(const QString &argument : arguments){ argumentBytes << argument.toLocal8Bit(); }
  QVector<char*> argumentPointers;
  for(QByteArray &bytes : argumentBytes){ argumentPointers << bytes.data(); }
  argumentPointers << nullptr;

  QList<QByteArray> environmentBytes;
  for(const QString &entry : environment.toStringList()){ environmentBytes << entry.toLocal8Bit(); }
  QVector<char*> environmentPointers;
  for(QByteArray &bytes : environmentBytes){ environmentPointers << bytes.data(); }
  environmentPointers << nullptr;

  QString startDirectory = directory;
  if(startDirectory.isEmpty() || !QDir(startDirectory).exists()){ startDirectory = QDir::homePath(); }
  QByteArray directoryBytes = QFile::encodeName(startDirectory);

  struct winsize size;
  memset(&size, 0, sizeof(size));
  size.ws_row = rows;
  size.ws_col = columns;

  int newMasterFd = -1;
  pid_t pid = forkpty(&newMasterFd, nullptr, nullptr, &size);
  if(pid < 0){ return false; }

  if(pid == 0){
    //The child process does these steps:
    //1. Set the signals back to their defaults.
    //2. Go to the directory.
    //3. Run the program.
    signal(SIGCHLD, SIG_DFL);
    signal(SIGHUP, SIG_DFL);
    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
    signal(SIGTERM, SIG_DFL);
    signal(SIGPIPE, SIG_DFL);
    signal(SIGTSTP, SIG_DFL);
    signal(SIGTTIN, SIG_DFL);
    signal(SIGTTOU, SIG_DFL);
    if(chdir(directoryBytes.constData()) != 0){
      //The child stays in the directory of the parent.
    }
    execve(programBytes.constData(), argumentPointers.data(), environmentPointers.data());
    _exit(127); //The program did not start.
  }

  //The parent process continues here.
  masterFd = newMasterFd;
  childPid = pid;
  fcntl(masterFd, F_SETFL, fcntl(masterFd, F_GETFL) | O_NONBLOCK);
  fcntl(masterFd, F_SETFD, fcntl(masterFd, F_GETFD) | FD_CLOEXEC);
#ifdef IUTF8
  //This flag makes the line editor of the kernel (backspace) use each UTF-8 character as one unit.
  struct termios settings;
  if(tcgetattr(masterFd, &settings) == 0){
    settings.c_iflag |= IUTF8;
    tcsetattr(masterFd, TCSANOW, &settings);
  }
#endif

  readNotifier = new QSocketNotifier(masterFd, QSocketNotifier::Read, this);
  connect(readNotifier, &QSocketNotifier::activated, this, &Pty::readReady);
  writeNotifier = new QSocketNotifier(masterFd, QSocketNotifier::Write, this);
  writeNotifier->setEnabled(false);
  connect(writeNotifier, &QSocketNotifier::activated, this, &Pty::writeReady);
  exitTimer->start();
  return true;
}

bool Pty::isRunning() const{
  return (childPid > 0);
}

void Pty::write(const QByteArray &bytes){
  if(masterFd < 0 || bytes.isEmpty()){ return; }
  pendingWrite.append(bytes);
  writeReady();
}

void Pty::resize(int rows, int columns, int pixelWidth, int pixelHeight){
  if(masterFd < 0){ return; }
  struct winsize size;
  memset(&size, 0, sizeof(size));
  size.ws_row = rows;
  size.ws_col = columns;
  size.ws_xpixel = pixelWidth;
  size.ws_ypixel = pixelHeight;
  ioctl(masterFd, TIOCSWINSZ, &size);
}

qint64 Pty::processId() const{
  return childPid;
}

qint64 Pty::foregroundProcessGroup() const{
  if(masterFd < 0){ return -1; }
  return tcgetpgrp(masterFd);
}

void Pty::terminate(){
  exitTimer->stop();
  closeMaster();
  if(childPid <= 0){ return; }
  pid_t pid = childPid;
  childPid = -1;
  //First send a request to stop. This is the same signal that a closed terminal window sends.
  kill(pid, SIGHUP);
  int status = 0;
  for(int attempt = 0; attempt < 20; attempt++){
    if(waitpid(pid, &status, WNOHANG) != 0){ return; } //The program stopped (or its exit status was collected before).
    usleep(10000);
  }
  kill(pid, SIGKILL);
  waitpid(pid, &status, 0);
}

// === PRIVATE SLOTS ===
void Pty::readReady(){
  if(masterFd < 0){ return; }
  //Do one read for each call. Then the event loop can paint between two blocks of a long output.
  char buffer[65536];
  ssize_t count = ::read(masterFd, buffer, sizeof(buffer));
  if(count > 0){
    emit dataReceived(QByteArray(buffer, count));
    return;
  }
  if(count < 0 && (errno == EAGAIN || errno == EINTR)){ return; }
  //This is the end of file (FreeBSD: 0 bytes, Linux: EIO). No program remains on the terminal.
  closeMaster();
  checkChildExit();
}

void Pty::writeReady(){
  if(masterFd < 0){ pendingWrite.clear(); return; }
  while(!pendingWrite.isEmpty()){
    ssize_t count = ::write(masterFd, pendingWrite.constData(), pendingWrite.size());
    if(count > 0){
      pendingWrite.remove(0, count);
    }else if(count < 0 && errno == EINTR){
      continue;
    }else if(count < 0 && errno == EAGAIN){
      break; //The terminal is full. Continue when it can accept more bytes.
    }else{
      pendingWrite.clear(); //A write error occurred. The program does not exist now.
    }
  }
  writeNotifier->setEnabled(!pendingWrite.isEmpty());
}

void Pty::checkChildExit(){
  if(childPid <= 0){ return; }
  int status = 0;
  pid_t result = waitpid(childPid, &status, WNOHANG);
  if(result == 0){ return; } //The program is still in operation.
  childPid = -1;
  exitTimer->stop();

  //Read the last output before this function closes the terminal.
  while(masterFd >= 0){
    char buffer[65536];
    ssize_t count = ::read(masterFd, buffer, sizeof(buffer));
    if(count <= 0){ break; }
    emit dataReceived(QByteArray(buffer, count));
  }
  closeMaster();

  int exitCode = -1;
  if(result > 0 && WIFEXITED(status)){ exitCode = WEXITSTATUS(status); }
  else if(result > 0 && WIFSIGNALED(status)){ exitCode = 128 + WTERMSIG(status); }
  emit finished(exitCode);
}

// === PRIVATE ===
void Pty::closeMaster(){
  if(masterFd < 0){ return; }
  //Delete the notifiers before you close the descriptor.
  delete readNotifier;
  readNotifier = nullptr;
  delete writeNotifier;
  writeNotifier = nullptr;
  ::close(masterFd);
  masterFd = -1;
  pendingWrite.clear();
}
