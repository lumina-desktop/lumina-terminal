//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "SessionInfo.h"

#include <QRegularExpression>
#include <QSysInfo>
#include <QUrl>

#include <pwd.h>
#include <sys/types.h>

SessionInfo::SessionInfo(QObject *parent) : QObject(parent){
  ownHostName = QSysInfo::machineHostName();
  currentHost = ownHostName;
  currentRoot = false;
  currentRemote = false;
  currentIntegration = false;
}

QString SessionInfo::localHostName() const{ return ownHostName; }
QString SessionInfo::host() const{ return currentHost; }
QString SessionInfo::user() const{ return currentUser; }
QString SessionInfo::workingDirectory() const{ return currentDirectory; }
QString SessionInfo::localDirectory() const{ return currentLocalDirectory; }
bool SessionInfo::isRoot() const{ return currentRoot; }
bool SessionInfo::isRemote() const{ return currentRemote; }
QString SessionInfo::sshCommand() const{ return currentSshCommand; }
QString SessionInfo::runningCommand() const{ return currentRunningCommand; }
bool SessionInfo::hasShellIntegration() const{ return currentIntegration; }

void SessionInfo::setLocalHostName(const QString &name){
  ownHostName = name;
}

void SessionInfo::handleOsc(int command, const QByteArray &payload, qint64 foregroundProcessId){
  if(command != 7 && command != 1337){ return; }
  //A report from a different program replaces all the data of the report before it.
  if(integrationReport.processId != foregroundProcessId){
    integrationReport = Report();
    integrationReport.processId = foregroundProcessId;
  }
  QString text = QString::fromUtf8(payload);
  if(command == 7){
    //The format of OSC 7 is file://host/directory.
    QUrl url(text);
    if(url.scheme() == "file"){
      if(!url.host().isEmpty()){ integrationReport.host = url.host(); }
      integrationReport.directory = url.path();
    }
  }else{
    //The format of OSC 1337 is Key=value.
    QString key = text.section('=', 0, 0);
    QString value = text.section('=', 1);
    if(key == "RemoteHost"){
      integrationReport.user = value.section('@', 0, 0);
      integrationReport.host = value.section('@', 1);
    }else if(key == "CurrentDir"){
      integrationReport.directory = value;
    }
  }
}

void SessionInfo::handleTitle(const QString &title, qint64 foregroundProcessId){
  //Many shells set the title to "user@host:directory" before each prompt.
  static const QRegularExpression pattern("^([A-Za-z_][A-Za-z0-9_.-]*)@([A-Za-z0-9][A-Za-z0-9_.-]*):\\s*(\\S.*)$");
  QRegularExpressionMatch match = pattern.match(title);
  //A title of a different type gives no data (example: an editor shows its file name). Keep the known values.
  if(!match.hasMatch()){ return; }
  titleReport.processId = foregroundProcessId;
  titleReport.user = match.captured(1);
  titleReport.host = match.captured(2);
  titleReport.directory = match.captured(3).trimmed();
  titleReport.root = (titleReport.user == "root");
}

void SessionInfo::update(const ProcessDetails &shell, const ProcessDetails &foregroundProcess, const QString &cursorLine){
  //When it is not possible to read the foreground process, use the shell.
  ProcessDetails foreground = foregroundProcess.valid ? foregroundProcess : shell;
  bool atShell = (foreground.processId == shell.processId);

  // --- Source 2: the local process ---
  QString newHost = ownHostName;
  QString newUser = foreground.userName;
  bool newRoot = (foreground.userId == 0);
  //The program cannot read the directory of a process of a different user (example: a root shell under sudo).
  //For a restart, the directory of the shell of this terminal is sufficient.
  //As the current directory, that value is not correct.
  //The current directory stays empty unless a different source knows it.
  QString newLocalDirectory = foreground.workingDirectory.isEmpty() ? shell.workingDirectory : foreground.workingDirectory;
  QString newDirectory = foreground.workingDirectory;
  bool directoryIsLocal = true;
  QString newSshCommand;
  bool sshRoot = false;
  //A program that is not the shell of the terminal owns the terminal. Keep its command line for a restart.
  QString newRunningCommand;
  if(!atShell){ newRunningCommand = commandLine(foreground.arguments); }
  if(foreground.programName == "ssh"){
    QString sshUser;
    QString sshHost;
    if(parseSshArguments(foreground.arguments, sshUser, sshHost)){
      newHost = sshHost;
      if(!sshUser.isEmpty()){ newUser = sshUser; }
      sshRoot = (newUser == "root");
      newSshCommand = quoteArguments(foreground.arguments);
    }
  }

  // --- Source 3: the prompt on the cursor line ---
  //Use this source only when a program is between the terminal and the shell that prints the prompt.
  //The last prompt that the function read stays valid while that program is in operation.
  //The reason is that the cursor line shows other text while a command prints its output.
  bool promptValid = false;
  if(atShell){
    promptReport = Report();
  }else{
    QString promptUser;
    QString promptHost;
    bool promptRoot = false;
    if(readPrompt(cursorLine, promptUser, promptHost, promptRoot)){
      promptReport.processId = foreground.processId;
      promptReport.user = promptUser;
      promptReport.host = promptHost;
      promptReport.root = promptRoot;
    }
    promptValid = (promptReport.processId == foreground.processId);
  }
  if(promptValid){
    newUser = promptReport.user;
    newHost = promptReport.host;
    newRoot = newRoot || promptReport.root;
  }else{
    newRoot = newRoot || sshRoot;
  }

  // --- Source 4: the window title "user@host:directory" ---
  //As for the prompt, use this source only while a different program owns the terminal.
  bool titleValid = (!atShell && titleReport.processId == foreground.processId);
  if(titleValid){
    newUser = titleReport.user;
    newHost = titleReport.host;
    newRoot = newRoot || titleReport.root;
    newDirectory = titleReport.directory;
    directoryIsLocal = false;
    //"~" is the home directory of that user. The program can find this directory only on this machine.
    if(newDirectory.startsWith('~') && sameHost(newHost, ownHostName)){
      struct passwd *entry = getpwnam(newUser.toLocal8Bit().constData());
      if(entry != nullptr && entry->pw_dir != nullptr){
        newDirectory = QString::fromLocal8Bit(entry->pw_dir) + newDirectory.mid(1);
      }
    }
  }

  // --- Source 1: shell integration ---
  bool integrationValid = (integrationReport.processId == foreground.processId)
      && !(integrationReport.user.isEmpty() && integrationReport.host.isEmpty() && integrationReport.directory.isEmpty());
  if(integrationValid){
    if(!integrationReport.user.isEmpty()){ newUser = integrationReport.user; }
    if(!integrationReport.host.isEmpty()){ newHost = integrationReport.host; }
    if(!integrationReport.directory.isEmpty()){
      newDirectory = integrationReport.directory;
      directoryIsLocal = false;
    }
    newRoot = newRoot || (integrationReport.user == "root");
  }

  bool newRemote = !sameHost(newHost, ownHostName);
  //The directory of the local process gives no data about the directory on a different machine.
  if(newRemote && directoryIsLocal){ newDirectory.clear(); }

  bool same = (newHost == currentHost && newUser == currentUser && newDirectory == currentDirectory
      && newLocalDirectory == currentLocalDirectory && newSshCommand == currentSshCommand
      && newRunningCommand == currentRunningCommand && newRoot == currentRoot && newRemote == currentRemote && integrationValid == currentIntegration);
  if(same){ return; }
  currentHost = newHost;
  currentUser = newUser;
  currentDirectory = newDirectory;
  currentLocalDirectory = newLocalDirectory;
  currentSshCommand = newSshCommand;
  currentRunningCommand = newRunningCommand;
  currentRoot = newRoot;
  currentRemote = newRemote;
  currentIntegration = integrationValid;
  emit changed();
}

// === HELPERS ===
bool SessionInfo::parseSshArguments(const QStringList &arguments, QString &user, QString &host){
  //The options of ssh that have a value after them.
  static const QString optionsWithValue = "BbcDEeFIiJLlmOoPpRSWw";
  user.clear();
  host.clear();
  QString destination;
  for(int index = 1; index < arguments.length(); index++){
    const QString &argument = arguments.at(index);
    if(argument == "--"){
      if(index + 1 < arguments.length()){ destination = arguments.at(index + 1); }
      break;
    }
    if(!argument.startsWith('-') || argument.length() < 2){
      destination = argument; //This is the first word that is not an option.
      break;
    }
    //One word can contain more than one option. Examples: "-vp 22" and "-vp22".
    for(int position = 1; position < argument.length(); position++){
      QChar option = argument.at(position);
      if(!optionsWithValue.contains(option)){ continue; }
      QString value = argument.mid(position + 1);
      if(value.isEmpty() && index + 1 < arguments.length()){
        index++;
        value = arguments.at(index);
      }
      if(option == 'l'){ user = value; }
      break;
    }
  }
  if(destination.isEmpty()){ return false; }
  if(destination.startsWith("ssh://")){
    QUrl url(destination);
    if(!url.userName().isEmpty()){ user = url.userName(); }
    host = url.host();
  }else if(destination.contains('@')){
    user = destination.section('@', 0, -2);
    host = destination.section('@', -1);
  }else{
    host = destination;
  }
  return !host.isEmpty();
}

bool SessionInfo::readPrompt(const QString &line, QString &user, QString &host, bool &root){
  PromptMatch match = matchPrompt(line);
  if(!match.valid){ return false; }
  user = match.user;
  host = match.host;
  root = match.root;
  return true;
}

PromptMatch SessionInfo::matchPrompt(const QString &line){
  //The pattern is an optional bracket at the start, then user@host, then all text up to the first prompt character.
  static const QRegularExpression pattern(
      "^\\s*[\\[(]?([A-Za-z_][A-Za-z0-9_.-]*)@([A-Za-z0-9][A-Za-z0-9_.-]*)[^#$%>]{0,200}([#$%>])");
  PromptMatch result;
  QRegularExpressionMatch match = pattern.match(line);
  if(!match.hasMatch()){ return result; }
  result.valid = true;
  result.user = match.captured(1);
  result.host = match.captured(2);
  result.root = (match.captured(3) == "#" || result.user == "root");
  result.userStart = match.capturedStart(1);
  result.hostStart = match.capturedStart(2);
  result.markPosition = match.capturedStart(3);
  //Example: "[user@host directory (branch)]$". The integration script adds this branch.
  static const QRegularExpression branchPattern(" \\(([^()\\s]+)\\)\\]?\\s*$");
  QRegularExpressionMatch branchMatch = branchPattern.match(line.left(result.markPosition));
  if(branchMatch.hasMatch()){
    result.branch = branchMatch.captured(1);
    result.branchStart = branchMatch.capturedStart(1);
  }
  return result;
}

int SessionInfo::hostHue(const QString &host){
  //This is a fixed, simple hash (FNV-1a). As a result, a host keeps its color in each version of the program.
  quint32 hash = 2166136261u;
  const QByteArray bytes = host.toLower().toUtf8();
  for(char byte : bytes){
    hash ^= static_cast<unsigned char>(byte);
    hash *= 16777619u;
  }
  //The result is a hue from 30 to 329. This range contains all hues but not the red range around 0.
  return 30 + static_cast<int>(hash % 300u);
}

QString SessionInfo::quoteArguments(const QStringList &arguments){
  static const QRegularExpression safe("^[A-Za-z0-9_@%+=:,./-]+$");
  QStringList words;
  for(const QString &argument : arguments){
    if(safe.match(argument).hasMatch()){
      words << argument;
    }else{
      //Single quotes keep all characters as they are. The function writes a single quote in the text as '\''.
      QString quoted = argument;
      quoted.replace("'", "'\\''");
      words << "'" + quoted + "'";
    }
  }
  return words.join(' ');
}

QString SessionInfo::commandLine(const QStringList &arguments){
  if(arguments.isEmpty() || arguments.first().isEmpty()){ return QString(); }
  //The system starts a login shell with a name such as "-bash". A shell cannot run that name.
  if(arguments.first().startsWith('-')){ return QString(); }
  //The terminal types the command line into the shell. A control character (examples: new line, tab)
  //in that text can run the command or change the text. Do not keep such a command line.
  for(const QString &argument : arguments){
    for(QChar character : argument){
      if(character.unicode() < 0x20 || character.unicode() == 0x7f){ return QString(); }
    }
  }
  return quoteArguments(arguments);
}

bool SessionInfo::sameHost(const QString &first, const QString &second){
  //Network addresses have no domain part. Compare them as they are.
  static const QRegularExpression address("^[0-9.]+$|:");
  if(address.match(first).hasMatch() || address.match(second).hasMatch()){
    return (first.toLower() == second.toLower());
  }
  QString firstName = first.section('.', 0, 0).toLower();
  QString secondName = second.section('.', 0, 0).toLower();
  return (firstName == secondName);
}
