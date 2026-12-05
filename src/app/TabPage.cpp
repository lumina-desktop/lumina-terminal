//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "TabPage.h"

#include <QDir>
#include <QRegularExpression>
#include <QVBoxLayout>

#include "HistoryLogger.h"
#include "SessionInfo.h"
#include "TerminalFactory.h"
#include "TerminalWidget.h"

//The program gives numbers to the tabs in the sequence of their creation.
static int createdTabCount = 0;

//A terminal has this property when its saved directory did not exist at the start of the program.
//The value is the saved directory.
static const char *missingDirectoryProperty = "missingDirectory";

//This function gives "text" in a form that a shell reads as one word.
//If the text has only safe characters, the function does not change it.
static QString quotedForShell(const QString &text){
  static const QRegularExpression unsafeCharacter("[^A-Za-z0-9_/.,:@%+-]");
  if(!text.contains(unsafeCharacter)){ return text; }
  QString quoted = text;
  quoted.replace("'", "'\\''");
  return "'" + quoted + "'";
}

TabPage::TabPage(Settings *programSettings, const QString &directory, QWidget *parent, int windowNumber) : QWidget(parent){
  settings = programSettings;
  windowNumberValue = windowNumber;
  setup();
  current = createTerminal(directory);
  rootSplitter->addWidget(current);
  this->setFocusProxy(current);
}

TabPage::TabPage(Settings *programSettings, const SplitNode &layout, QWidget *parent, int windowNumber) : QWidget(parent){
  settings = programSettings;
  windowNumberValue = windowNumber;
  setup();
  if(layout.isTerminal){
    rootSplitter->addWidget(restoreTerminal(layout));
  }else{
    rootSplitter->setOrientation(layout.sideBySide ? Qt::Horizontal : Qt::Vertical);
    buildChildren(rootSplitter, layout);
  }
  current = terminals().first();
  this->setFocusProxy(current);
  updateActiveIndicators();
}

TabPage::~TabPage(){
}

int TabPage::tabNumber() const{
  return tabNumberValue;
}

QString TabPage::historyBaseName(TerminalWidget *terminal) const{
  if(terminal == nullptr){ return QString(); }
  HistoryLogger *logger = terminal->findChild<HistoryLogger*>();
  if(logger == nullptr){ return QString(); }
  return logger->baseName();
}

SplitNode TabPage::exportLayout() const{
  return exportNode(rootSplitter);
}

QList<TerminalWidget*> TabPage::terminals() const{
  return rootSplitter->findChildren<TerminalWidget*>();
}

TerminalWidget* TabPage::currentTerminal() const{
  return current;
}

TerminalWidget* TabPage::split(Qt::Orientation orientation){
  if(current == nullptr){ return nullptr; }
  TerminalWidget *source = current;
  QSplitter *parentSplitter = qobject_cast<QSplitter*>(source->parentWidget());
  if(parentSplitter == nullptr){ return nullptr; }

  //The new terminal starts in the directory of the current terminal.
  source->refreshSessionInfo();
  QString directory = source->sessionInfo()->localDirectory();
  TerminalWidget *added = createTerminal(directory);

  int index = parentSplitter->indexOf(source);
  //A splitter with one terminal has no orientation at this time. Give it the necessary orientation.
  if(parentSplitter->count() == 1){ parentSplitter->setOrientation(orientation); }
  if(parentSplitter->orientation() == orientation){
    //The orientation is the same. The new terminal becomes the subsequent neighbor.
    parentSplitter->insertWidget(index + 1, added);
    shareSpaceEqually(parentSplitter);
  }else{
    //The orientation is different. A new splitter replaces the terminal and holds the two terminals.
    QList<int> sizes = parentSplitter->sizes();
    QSplitter *inner = createSplitter(orientation);
    parentSplitter->replaceWidget(index, inner);
    inner->addWidget(source);
    inner->addWidget(added);
    parentSplitter->setSizes(sizes);
    shareSpaceEqually(inner);
  }
  source->show();
  added->show();
  makeCurrent(added);
  emit layoutChanged();
  return added;
}

void TabPage::closeTerminal(TerminalWidget *terminal){
  if(terminal == nullptr || !terminals().contains(terminal)){ return; }
  QSplitter *parentSplitter = qobject_cast<QSplitter*>(terminal->parentWidget());
  bool wasCurrent = (terminal == current);

  //The focus goes to the neighbor that was in the same split as the closed terminal.
  TerminalWidget *successor = nullptr;
  if(parentSplitter != nullptr && parentSplitter->count() > 1){
    int index = parentSplitter->indexOf(terminal);
    QWidget *neighbor = parentSplitter->widget(index > 0 ? index - 1 : index + 1);
    successor = qobject_cast<TerminalWidget*>(neighbor);
    //The neighbor can be a splitter. Then use a terminal in that splitter.
    if(successor == nullptr && neighbor != nullptr){ successor = neighbor->findChild<TerminalWidget*>(); }
  }

  //Remove the terminal from the tree now.
  //Qt deletes the object when the program returns to the event loop.
  terminal->hide();
  terminal->setParent(nullptr);
  terminal->deleteLater();

  //A splitter with only one child is not necessary. The child replaces the splitter.
  if(parentSplitter != nullptr && parentSplitter != rootSplitter && parentSplitter->count() == 1){
    QWidget *remaining = parentSplitter->widget(0);
    QSplitter *outer = qobject_cast<QSplitter*>(parentSplitter->parentWidget());
    if(outer != nullptr){
      QList<int> sizes = outer->sizes();
      outer->replaceWidget(outer->indexOf(parentSplitter), remaining);
      remaining->show();
      outer->setSizes(sizes);
      parentSplitter->hide();
      parentSplitter->setParent(nullptr);
      parentSplitter->deleteLater();
    }
  }

  QList<TerminalWidget*> remainingTerminals = terminals();
  if(remainingTerminals.isEmpty()){
    current = nullptr;
    emit finished();
    return;
  }
  if(wasCurrent){
    current = nullptr;
    makeCurrent(remainingTerminals.contains(successor) ? successor : remainingTerminals.first());
  }
  updateActiveIndicators();
  emit sessionChanged();
  emit layoutChanged();
}

void TabPage::closeCurrentTerminal(){
  closeTerminal(current);
}

void TabPage::focusNeighbor(int horizontal, int vertical){
  if(current == nullptr){ return; }
  QRect currentArea(current->mapTo(this, QPoint(0, 0)), current->size());
  TerminalWidget *best = nullptr;
  int bestDistance = 0;
  const QList<TerminalWidget*> all = terminals();
  for(TerminalWidget *other : all){
    if(other == current){ continue; }
    QRect area(other->mapTo(this, QPoint(0, 0)), other->size());
    //Use only the terminals that are fully on the applicable side.
    if(horizontal > 0 && area.left() < currentArea.right()){ continue; }
    if(horizontal < 0 && area.right() > currentArea.left()){ continue; }
    if(vertical > 0 && area.top() < currentArea.bottom()){ continue; }
    if(vertical < 0 && area.bottom() > currentArea.top()){ continue; }
    QPoint difference = area.center() - currentArea.center();
    int distance = difference.manhattanLength();
    if(best == nullptr || distance < bestDistance){
      best = other;
      bestDistance = distance;
    }
  }
  if(best != nullptr){ makeCurrent(best); }
}

void TabPage::applySettings(){
  const QList<TerminalWidget*> all = terminals();
  for(TerminalWidget *terminal : all){
    terminal->setTerminalOptions(TerminalFactory::options(settings, this->palette()));
    updateHistoryLogger(terminal);
  }
}

void TabPage::setContextMenuActions(const QList<QAction*> &actions){
  contextMenuActions = actions;
  const QList<TerminalWidget*> all = terminals();
  for(TerminalWidget *terminal : all){ terminal->setContextMenuActions(actions); }
}

QString TabPage::title() const{
  if(current == nullptr){ return QString(); }
  return current->title();
}

bool TabPage::hasRootTerminal() const{
  const QList<TerminalWidget*> all = terminals();
  for(TerminalWidget *terminal : all){
    if(terminal->sessionInfo()->isRoot()){ return true; }
  }
  return false;
}

bool TabPage::isBusy() const{
  const QList<TerminalWidget*> all = terminals();
  for(TerminalWidget *terminal : all){
    if(!terminal->isIdle()){ return true; }
  }
  return false;
}

// === PRIVATE SLOTS ===
void TabPage::terminalFocused(){
  //The user clicked in a terminal.
  makeCurrent(qobject_cast<TerminalWidget*>(sender()));
}

void TabPage::terminalFinished(){
  //The shell of this terminal stopped.
  closeTerminal(qobject_cast<TerminalWidget*>(sender()));
}

// === PRIVATE ===
void TabPage::updateHistoryLogger(TerminalWidget *terminal){
  //The logger is a child of its terminal. Qt deletes the logger together with the terminal.
  HistoryLogger *logger = terminal->findChild<HistoryLogger*>();
  if(!settings->historyEnabled()){
    delete logger;
    return;
  }
  if(logger != nullptr){ return; }
  logger = new HistoryLogger(settings->historyDirectory(), terminal->sessionInfo()->localHostName(),
      windowNumberValue, tabNumberValue, terminal->property("paneNumber").toInt(), terminal);
  connect(terminal, &TerminalWidget::outputReceived, logger, &HistoryLogger::writeOutput);
  connect(terminal, &TerminalWidget::commandEntered, logger, [terminal, logger](QString command){
    SessionInfo *session = terminal->sessionInfo();
    logger->writeCommand(session->user(), session->host(), session->workingDirectory(), command);
  });
}

void TabPage::updateActiveIndicators(){
  const QList<TerminalWidget*> all = terminals();
  for(TerminalWidget *terminal : all){
    terminal->setActiveIndicator(all.count() > 1 && terminal == current);
  }
}

void TabPage::setup(){
  createdTabCount++;
  tabNumberValue = createdTabCount;
  nextPaneNumber = 1;
  current = nullptr;
  rootSplitter = createSplitter(Qt::Horizontal);
  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(rootSplitter);
}

QSplitter* TabPage::createSplitter(Qt::Orientation orientation){
  QSplitter *splitter = new QSplitter(orientation);
  splitter->setChildrenCollapsible(false);
  //The user moved a handle.
  connect(splitter, &QSplitter::splitterMoved, this, &TabPage::layoutChanged);
  return splitter;
}

void TabPage::buildChildren(QSplitter *splitter, const SplitNode &node){
  for(const SplitNode &child : node.children){
    if(child.isTerminal){
      splitter->addWidget(restoreTerminal(child));
    }else{
      QSplitter *inner = createSplitter(child.sideBySide ? Qt::Horizontal : Qt::Vertical);
      splitter->addWidget(inner);
      buildChildren(inner, child);
    }
  }
  if(node.sizes.count() == splitter->count()){ splitter->setSizes(node.sizes); }
  else{ shareSpaceEqually(splitter); }
}

SplitNode TabPage::exportNode(QWidget *widget) const{
  SplitNode node;
  TerminalWidget *terminal = qobject_cast<TerminalWidget*>(widget);
  if(terminal != nullptr){
    terminal->refreshSessionInfo();
    node.directory = terminal->sessionInfo()->localDirectory();
    node.command = terminal->sessionInfo()->runningCommand();
    //The saved directory of this terminal did not exist when the program started.
    //Keep the saved directory while the shell stays in the home directory.
    QString missingDirectory = terminal->property(missingDirectoryProperty).toString();
    if(!missingDirectory.isEmpty()){
      bool shellMoved = !node.directory.isEmpty() && QDir(node.directory) != QDir::home();
      if(shellMoved){ terminal->setProperty(missingDirectoryProperty, QVariant()); }
      else{ node.directory = missingDirectory; }
    }
    return node;
  }
  QSplitter *splitter = qobject_cast<QSplitter*>(widget);
  if(splitter == nullptr || splitter->count() == 0){ return node; }
  //A splitter with one child is not a split.
  if(splitter->count() == 1){ return exportNode(splitter->widget(0)); }
  node.isTerminal = false;
  node.sideBySide = (splitter->orientation() == Qt::Horizontal);
  node.sizes = splitter->sizes();
  for(int index = 0; index < splitter->count(); index++){ node.children << exportNode(splitter->widget(index)); }
  return node;
}

void TabPage::makeCurrent(TerminalWidget *terminal){
  if(terminal == nullptr){ return; }
  bool changed = (terminal != current);
  current = terminal;
  this->setFocusProxy(current);
  //The function requests the focus only when the terminal does not have it.
  //The program also calls this function immediately after the terminal received the focus.
  if(!current->hasFocus()){ current->setFocus(); }
  updateActiveIndicators();
  if(changed){
    emit currentTerminalChanged();
    emit titleChanged();
  }
}

TerminalWidget* TabPage::createTerminal(const QString &directory, const QString &command){
  TerminalWidget *terminal = new TerminalWidget(TerminalFactory::options(settings, this->palette()));
  //If a program was in operation in the terminal (examples: ssh, top), the program writes its command
  //on the command line. The program does not run the command. The user decides whether to start it again.
  if(!command.isEmpty()){ terminal->setInitialInput(command.toUtf8()); }
  terminal->setProperty("paneNumber", nextPaneNumber);
  nextPaneNumber++;
  updateHistoryLogger(terminal);
  terminal->setContextMenuActions(contextMenuActions);
  connect(terminal, &TerminalWidget::focused, this, &TabPage::terminalFocused);
  //The connection is queued.
  //The page must not remove the terminal while the terminal reports the end of its program.
  connect(terminal, &TerminalWidget::finished, this, &TabPage::terminalFinished, Qt::QueuedConnection);
  connect(terminal, &TerminalWidget::titleChanged, this, &TabPage::titleChanged);
  connect(terminal, &TerminalWidget::sessionInfoChanged, this, &TabPage::sessionChanged);
  terminal->startShell(directory.isEmpty() ? QDir::homePath() : directory);
  return terminal;
}

TerminalWidget* TabPage::restoreTerminal(const SplitNode &node){
  TerminalWidget *terminal = createTerminal(node.directory, node.command);
  if(node.directory.isEmpty() || QDir(node.directory).exists()){ return terminal; }
  //The saved directory does not exist at this time. For example, its drive is not attached.
  //The shell is in the home directory.
  terminal->setProperty(missingDirectoryProperty, node.directory);
  //The program does not run the command. The user runs the command when the directory is available.
  //A saved command has priority, because the terminal types only one command.
  if(node.command.isEmpty()){ terminal->setInitialInput("cd " + quotedForShell(node.directory).toUtf8()); }
  return terminal;
}

void TabPage::shareSpaceEqually(QSplitter *splitter){
  QList<int> sizes;
  for(int index = 0; index < splitter->count(); index++){ sizes << 1000; }
  splitter->setSizes(sizes);
}
