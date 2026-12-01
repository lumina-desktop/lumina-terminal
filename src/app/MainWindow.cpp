//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "MainWindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFontInfo>
#include <QPointer>
#include <QIcon>
#include <QMessageBox>
#include <QMouseEvent>
#include <QTabBar>
#include <QTime>
#include <QToolButton>

#include <QVBoxLayout>

#include "ConfigDialog.h"
#include "FindBar.h"
#include "GitBranch.h"
#include "HistorySearchDialog.h"
#include "SessionInfo.h"
#include "TabBarStyle.h"
#include "TabPage.h"
#include "TerminalFactory.h"
#include "TerminalWidget.h"

//The type of the data that a tab carries during a drag operation.
static const QString tabMimeType = "application/x-lumina-terminal-tab";

//This flag is true when a terminal window accepted the tab of the drag operation.
//The program cannot use the result of the drag operation for this purpose.
//On Wayland, the result of a drop on no window is the same as the result of an accepted drop.
static bool tabDropTaken = false;

//The program gives numbers to the windows in the sequence of their creation.
static int createdWindowCount = 0;

MainWindow::MainWindow(Settings *programSettings, QWidget *parent) : QMainWindow(parent){
  settings = programSettings;
  createdWindowCount++;
  windowNumber = createdWindowCount;
  this->setWindowTitle(tr("Lumina Terminal"));
  this->setWindowIcon(QIcon::fromTheme("utilities-terminal"));
  this->setAttribute(Qt::WA_DeleteOnClose, true);

  tabs = new QTabWidget(this);
  tabs->setDocumentMode(true);
  tabs->setMovable(true);
  tabs->setTabsClosable(true);
  tabs->setElideMode(Qt::ElideLeft);
  //The style draws the git branch at the end of a tab text in a color.
  //The style makes the color from the name of the git branch.
  tabStyle = new TabBarStyle();
  tabStyle->setParent(this);
  tabStyle->setBranchColored(settings->showGitBranch() && settings->identityColors());
  tabs->tabBar()->setStyle(tabStyle);
  //The tabs fill the window. The find bar comes into view below the tabs when the user opens it.
  findBar = new FindBar(this);
  findBar->hide();
  QWidget *central = new QWidget(this);
  QVBoxLayout *centralLayout = new QVBoxLayout(central);
  centralLayout->setContentsMargins(0, 0, 0, 0);
  centralLayout->setSpacing(0);
  centralLayout->addWidget(tabs, 1);
  centralLayout->addWidget(findBar);
  this->setCentralWidget(central);
  connect(findBar, &FindBar::findRequested, this, &MainWindow::findRequested);
  connect(findBar, &FindBar::closed, this, &MainWindow::findBarClosed);
  connect(findBar, &FindBar::historySearchRequested, this, &MainWindow::historySearchRequested);
  connect(tabs, &QTabWidget::tabCloseRequested, this, &MainWindow::tabCloseRequested);
  connect(tabs, &QTabWidget::currentChanged, this, &MainWindow::currentTabChanged);

  //Qt must know about the transparent background before it shows the window.
  //It is not possible to add a transparent background to a window that is open.
  //For this reason, each window can be transparent.
  //Then the option operates immediately when the user sets it to on.
  //The window itself then paints no background. The central widget fills the full area
  //with the normal window color. Only a terminal with an opacity below 1
  //replaces its own area with transparent pixels.
  this->setAttribute(Qt::WA_TranslucentBackground, true);
  central->setAutoFillBackground(true);

  // --- Actions. The shortcuts are the same as the shortcuts of Konsole. ---
  QAction *newTabAction = createAction(tr("New Tab"), "tab-new",
      { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T) }, &MainWindow::newTab);
  QAction *newWindowAction = createAction(tr("New Window"), "window-new",
      { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N) }, &MainWindow::newWindow);
  //On many keyboards, the user types "(" and ")" with Shift. The program accepts the two forms.
  QAction *splitLeftRightAction = createAction(tr("Split View Left/Right"), "view-split-left-right",
      { QKeySequence(Qt::CTRL | Qt::Key_ParenLeft), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_ParenLeft) }, &MainWindow::splitLeftRight);
  QAction *splitTopBottomAction = createAction(tr("Split View Top/Bottom"), "view-split-top-bottom",
      { QKeySequence(Qt::CTRL | Qt::Key_ParenRight), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_ParenRight) }, &MainWindow::splitTopBottom);
  QAction *closeTerminalAction = createAction(tr("Close Terminal"), "view-close",
      { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_W) }, &MainWindow::closeCurrentTerminal);
  QAction *detachAction = new QAction(QIcon::fromTheme("tab-detach"), tr("Detach Tab"), this);
  detachAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_H));
  connect(detachAction, &QAction::triggered, this, [this](){ detachCurrentTab(); });
  this->addAction(detachAction);
  QAction *clearAction = createAction(tr("Clear Scrollback and Reset"), "edit-clear-history",
      { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_K) }, &MainWindow::clearScrollbackAndReset);
  QAction *settingsAction = createAction(tr("Settings..."), "configure",
      { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Comma) }, &MainWindow::showSettings);

  createAction(tr("Next Tab"), "go-next", { QKeySequence(Qt::SHIFT | Qt::Key_Right) }, &MainWindow::nextTab);
  createAction(tr("Previous Tab"), "go-previous", { QKeySequence(Qt::SHIFT | Qt::Key_Left) }, &MainWindow::previousTab);
  createAction(tr("Move Tab to the Left"), "", { QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Left) }, &MainWindow::moveTabLeft);
  createAction(tr("Move Tab to the Right"), "", { QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Right) }, &MainWindow::moveTabRight);
  createAction(tr("Focus Left Terminal"), "", { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Left) }, &MainWindow::focusLeft);
  createAction(tr("Focus Right Terminal"), "", { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Right) }, &MainWindow::focusRight);
  createAction(tr("Focus Terminal Above"), "", { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Up) }, &MainWindow::focusAbove);
  createAction(tr("Focus Terminal Below"), "", { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Down) }, &MainWindow::focusBelow);
  createAction(tr("Enlarge Font"), "zoom-in",
      { QKeySequence(Qt::CTRL | Qt::Key_Plus), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Plus), QKeySequence(Qt::CTRL | Qt::Key_Equal) }, &MainWindow::enlargeFont);
  createAction(tr("Shrink Font"), "zoom-out", { QKeySequence(Qt::CTRL | Qt::Key_Minus) }, &MainWindow::shrinkFont);
  createAction(tr("Reset Font Size"), "zoom-original", { QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_0) }, &MainWindow::resetFont);
  createAction(tr("Full Screen"), "view-fullscreen", { QKeySequence(Qt::Key_F11) }, &MainWindow::toggleFullScreen);
  //This action stops the program and all its windows.
  //The program saves all the windows and opens them again at the subsequent start.
  QAction *quitAction = new QAction(QIcon::fromTheme("application-exit"), tr("Quit"), this);
  quitAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Q));
  connect(quitAction, &QAction::triggered, this, &MainWindow::quitRequested);
  this->addAction(quitAction);
  //This connection is for a tab that the user moves to a different position in the tab row.
  connect(tabs->tabBar(), &QTabBar::tabMoved, this, &MainWindow::layoutChanged);
  //This event filter is for a tab that the user moves out of the tab row.
  tabPressed = false;
  tabDragQueued = false;
  tabs->tabBar()->installEventFilter(this);
  //The user can drop tabs from other terminal windows on this window.
  this->setAcceptDrops(true);

  QAction *findAction = createAction(tr("Find..."), "edit-find",
      { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F) }, &MainWindow::showFindBar);
  QAction *historySearchAction = createAction(tr("Search Saved History..."), "view-history", {}, &MainWindow::showHistorySearch);

  //The menu of the saved ssh targets. This menu is a part of the right click menu.
  sshMenu = new QMenu(tr("SSH"), this);
  sshMenu->setIcon(QIcon::fromTheme("network-connect"));
  rebuildSshMenu();

  //The menu of the other windows. The user can move the current tab to one of them.
  //The program fills the menu when the menu opens.
  moveTabMenu = new QMenu(tr("Move Tab to Window"), this);
  moveTabMenu->setIcon(QIcon::fromTheme("tab-duplicate"));
  connect(moveTabMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildMoveTabMenu);

  contextMenuActions << findAction << historySearchAction << createSeparator()
      << newTabAction << newWindowAction << sshMenu->menuAction() << createSeparator()
      << splitLeftRightAction << splitTopBottomAction << closeTerminalAction << detachAction
      << moveTabMenu->menuAction() << createSeparator()
      << clearAction << createSeparator() << settingsAction << quitAction;

  // --- Corners of the tab row. The button for a new tab is on the left. The clock is on the right. ---
  QToolButton *newTabButton = new QToolButton(tabs);
  newTabButton->setDefaultAction(newTabAction);
  newTabButton->setAutoRaise(true);
  tabs->setCornerWidget(newTabButton, Qt::TopLeftCorner);
  clockLabel = new QLabel(tabs);
  clockLabel->setContentsMargins(8, 0, 8, 0);
  tabs->setCornerWidget(clockLabel, Qt::TopRightCorner);
  clockTimer = new QTimer(this);
  clockTimer->setInterval(1000);
  connect(clockTimer, &QTimer::timeout, this, &MainWindow::updateClock);
  clockTimer->start();
  updateClock();

  connect(settings, &Settings::changed, this, &MainWindow::settingsChanged);
}

MainWindow::~MainWindow(){
}

MainWindow* MainWindow::openWindow(Settings *settings, const QString &directory){
  MainWindow *window = new MainWindow(settings);
  TabPage *page = window->addTab(directory);
  //The window starts with 80 columns and 24 rows.
  QSize terminalSize = page->currentTerminal()->sizeHint();
  window->resize(terminalSize + QSize(0, window->tabs->tabBar()->sizeHint().height() + 4));
  window->show();
  return window;
}

MainWindow* MainWindow::openWindow(Settings *settings, const WindowLayout &layout){
  MainWindow *window = new MainWindow(settings);
  for(const TabLayout &tab : layout.tabs){
    window->addPage(new TabPage(settings, tab.root, nullptr, window->windowNumber));
  }
  if(window->tabs->count() == 0){ window->addTab(QString()); }
  window->tabs->setCurrentIndex(qBound(0, layout.currentTab, window->tabs->count() - 1));
  if(layout.width > 100 && layout.height > 100){
    window->resize(layout.width, layout.height);
  }else{
    QSize terminalSize = window->currentTerminal()->sizeHint();
    window->resize(terminalSize + QSize(0, window->tabs->tabBar()->sizeHint().height() + 4));
  }
  window->show();
  return window;
}

WindowLayout MainWindow::exportLayout() const{
  WindowLayout layout;
  layout.width = this->width();
  layout.height = this->height();
  layout.currentTab = tabs->currentIndex();
  for(int index = 0; index < tabs->count(); index++){
    TabPage *page = pageAt(index);
    if(page == nullptr || page->terminals().isEmpty()){ continue; }
    TabLayout tab;
    tab.root = page->exportLayout();
    layout.tabs << tab;
  }
  return layout;
}

TabPage* MainWindow::addTab(const QString &directory){
  TabPage *page = new TabPage(settings, directory, nullptr, windowNumber);
  addPage(page);
  return page;
}

void MainWindow::addPage(TabPage *page){
  page->setContextMenuActions(contextMenuActions);
  connect(page, &TabPage::titleChanged, this, &MainWindow::pageTitleChanged);
  connect(page, &TabPage::sessionChanged, this, &MainWindow::pageSessionChanged);
  connect(page, &TabPage::finished, this, &MainWindow::pageFinished);
  connect(page, &TabPage::layoutChanged, this, &MainWindow::layoutChanged);
  int index = tabs->addTab(page, QString());
  updateTab(page);
  tabs->setCurrentIndex(index);
  if(page->currentTerminal() != nullptr){ page->currentTerminal()->setFocus(); }
  emit layoutChanged();
}

int MainWindow::tabCount() const{
  return tabs->count();
}

TabPage* MainWindow::pageAt(int index) const{
  return qobject_cast<TabPage*>(tabs->widget(index));
}

QString MainWindow::tabTextOf(TabPage *page) const{
  int index = tabs->indexOf(page);
  if(index < 0){ return QString(); }
  return tabs->tabText(index);
}

TabPage* MainWindow::currentPage() const{
  return qobject_cast<TabPage*>(tabs->currentWidget());
}

TerminalWidget* MainWindow::currentTerminal() const{
  TabPage *page = currentPage();
  if(page == nullptr){ return nullptr; }
  return page->currentTerminal();
}

// === PUBLIC SLOTS ===
void MainWindow::showAndRaise(){
  this->showNormal();
  this->raise();
  this->activateWindow();
}

void MainWindow::newTab(){
  //The new tab starts in the directory of the current terminal.
  QString directory;
  TerminalWidget *terminal = currentTerminal();
  if(terminal != nullptr){
    terminal->refreshSessionInfo();
    directory = terminal->sessionInfo()->localDirectory();
  }
  addTab(directory);
}

void MainWindow::newWindow(){
  QString directory;
  TerminalWidget *terminal = currentTerminal();
  if(terminal != nullptr){
    terminal->refreshSessionInfo();
    directory = terminal->sessionInfo()->localDirectory();
  }
  emit windowOpened(openWindow(settings, directory));
}

void MainWindow::splitLeftRight(){
  if(currentPage() != nullptr){ currentPage()->split(Qt::Horizontal); }
}

void MainWindow::splitTopBottom(){
  if(currentPage() != nullptr){ currentPage()->split(Qt::Vertical); }
}

void MainWindow::closeCurrentTerminal(){
  TabPage *page = currentPage();
  TerminalWidget *terminal = currentTerminal();
  if(page == nullptr || terminal == nullptr){ return; }
  if(!terminal->isIdle() && !mayClose(1)){ return; }
  page->closeCurrentTerminal();
}

MainWindow* MainWindow::detachCurrentTab(){
  TabPage *page = currentPage();
  if(page == nullptr || tabs->count() < 2){ return nullptr; } //One tab alone already has a window of its own.
  //The page goes out of this window. The programs of the page continue to run.
  disconnect(page, nullptr, this, nullptr);
  tabs->removeTab(tabs->indexOf(page));
  MainWindow *window = new MainWindow(settings);
  window->addPage(page);
  window->resize(this->size());
  window->show();
  emit windowOpened(window);
  emit layoutChanged();
  return window;
}

void MainWindow::movePageTo(TabPage *page, MainWindow *target){
  if(page == nullptr || target == nullptr || target == this || tabs->indexOf(page) < 0){ return; }
  //The page goes out of this window. The programs of the page continue to run.
  disconnect(page, nullptr, this, nullptr);
  tabs->removeTab(tabs->indexOf(page));
  target->addPage(page);
  target->showAndRaise();
  emit layoutChanged();
  //This window is empty. All its tabs are now in the other window.
  if(tabs->count() == 0){ this->close(); }
}

QList<MainWindow*> MainWindow::otherWindows() const{
  QList<MainWindow*> others;
  const QWidgetList windows = QApplication::topLevelWidgets();
  for(QWidget *widget : windows){
    MainWindow *window = qobject_cast<MainWindow*>(widget);
    if(window != nullptr && window != this && window->isVisible()){ others << window; }
  }
  return others;
}

void MainWindow::nextTab(){
  if(tabs->count() < 2){ return; }
  tabs->setCurrentIndex((tabs->currentIndex() + 1) % tabs->count());
}

void MainWindow::previousTab(){
  if(tabs->count() < 2){ return; }
  tabs->setCurrentIndex((tabs->currentIndex() + tabs->count() - 1) % tabs->count());
}

void MainWindow::moveTabLeft(){ moveCurrentTab(-1); }
void MainWindow::moveTabRight(){ moveCurrentTab(1); }

void MainWindow::focusLeft(){ if(currentPage() != nullptr){ currentPage()->focusNeighbor(-1, 0); } }
void MainWindow::focusRight(){ if(currentPage() != nullptr){ currentPage()->focusNeighbor(1, 0); } }
void MainWindow::focusAbove(){ if(currentPage() != nullptr){ currentPage()->focusNeighbor(0, -1); } }
void MainWindow::focusBelow(){ if(currentPage() != nullptr){ currentPage()->focusNeighbor(0, 1); } }

void MainWindow::enlargeFont(){ changeFontSize(1); }
void MainWindow::shrinkFont(){ changeFontSize(-1); }
void MainWindow::resetFont(){ changeFontSize(0); }

void MainWindow::clearScrollbackAndReset(){
  if(currentTerminal() != nullptr){ currentTerminal()->clearScrollbackAndReset(); }
}

void MainWindow::toggleFullScreen(){
  if(this->isFullScreen()){ this->showNormal(); }
  else{ this->showFullScreen(); }
}

void MainWindow::showSettings(){
  ConfigDialog dialog(settings, this);
  dialog.exec();
  if(currentTerminal() != nullptr){ currentTerminal()->setFocus(); }
}

void MainWindow::showSshSettings(){
  ConfigDialog dialog(settings, this);
  dialog.showPage(ConfigDialog::SshPage);
  dialog.exec();
  if(currentTerminal() != nullptr){ currentTerminal()->setFocus(); }
}

void MainWindow::showFindBar(){
  findBar->activate();
}

void MainWindow::showHistorySearch(){
  historySearchRequested(QString());
}

TabPage* MainWindow::openSshTab(const QString &target){
  //The tab has a normal local shell. The program enters the ssh command in that shell.
  //When the connection stops, the tab stays open with that shell.
  QString directory;
  TerminalWidget *terminal = currentTerminal();
  if(terminal != nullptr){
    terminal->refreshSessionInfo();
    directory = terminal->sessionInfo()->localDirectory();
  }
  TabPage *page = addTab(directory);
  page->currentTerminal()->setInitialInput(QString("ssh %1\n").arg(target).toUtf8());
  return page;
}

// === PROTECTED ===
void MainWindow::closeEvent(QCloseEvent *event){
  int busyCount = 0;
  for(int index = 0; index < tabs->count(); index++){
    if(pageAt(index) != nullptr && pageAt(index)->isBusy()){ busyCount++; }
  }
  if(busyCount > 0 && !mayClose(busyCount)){
    event->ignore();
    return;
  }
  //The window sends this signal before it removes its parts.
  //Then the program can save the session with this window.
  emit closing(this);
  event->accept();
}

void MainWindow::resizeEvent(QResizeEvent *event){
  QMainWindow::resizeEvent(event);
  emit layoutChanged(); //The program saves the size of the window with the session.
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event){
  if(watched != tabs->tabBar()){ return QMainWindow::eventFilter(watched, event); }
  if(event->type() == QEvent::MouseButtonPress){
    QMouseEvent *mouseEvent = static_cast<QMouseEvent*>(event);
    tabPressed = (mouseEvent->button() == Qt::LeftButton && tabs->tabBar()->tabAt(mouseEvent->position().toPoint()) >= 0);
  }else if(event->type() == QEvent::MouseMove && tabPressed && !tabDragQueued){
    QMouseEvent *mouseEvent = static_cast<QMouseEvent*>(event);
    QRect row = tabs->tabBar()->rect().adjusted(-10000, -40, 10000, 40);
    if(!row.contains(mouseEvent->position().toPoint())){
      //The user moved the tab out of the tab row.
      //The drag operation starts after Qt completes the work for this event.
      tabDragQueued = true;
      QTimer::singleShot(0, this, [this](){ startTabDrag(); });
    }
  }else if(event->type() == QEvent::MouseButtonRelease && tabPressed){
    //The program comes here only if the user released the button before the drag operation started.
    tabPressed = false;
    QMouseEvent *mouseEvent = static_cast<QMouseEvent*>(event);
    //The user released the button above or below the tab row. The tab is then out of the row.
    //The program measures the position in this window. This procedure also operates on Wayland.
    QRect row = tabs->tabBar()->rect().adjusted(-10000, -40, 10000, 40);
    if(!row.contains(mouseEvent->position().toPoint())){
      //If the user released the button on a different terminal window, the tab goes into that window.
      //At all other positions, the tab becomes a new window.
      QPointer<MainWindow> target = windowAt(mouseEvent->globalPosition().toPoint());
      //This code runs after the tab row completes its own work for the release.
      QTimer::singleShot(0, this, [this, target](){
        if(target != nullptr){ movePageTo(currentPage(), target); }
        else{ detachCurrentTab(); }
      });
    }
  }
  return QMainWindow::eventFilter(watched, event);
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event){
  if(event->mimeData()->hasFormat(tabMimeType)){ event->acceptProposedAction(); }
  else{ event->ignore(); }
}

void MainWindow::dropEvent(QDropEvent *event){
  //The data identifies the program, the window and the tab. Refer to tabMimeData().
  const QStringList parts = QString::fromUtf8(event->mimeData()->data(tabMimeType)).split(' ');
  if(parts.count() != 3 || parts[0].toLongLong() != QCoreApplication::applicationPid()){
    event->ignore(); //The data is not a tab, or it is a tab of a different process of the terminal program.
    return;
  }
  QList<MainWindow*> windows = otherWindows();
  windows << this;
  MainWindow *source = nullptr;
  for(MainWindow *window : windows){
    if(window->windowNumber == parts[1].toInt()){ source = window; }
  }
  TabPage *page = (source != nullptr) ? source->pageAt(parts[2].toInt()) : nullptr;
  if(page == nullptr){
    event->ignore();
    return;
  }
  event->acceptProposedAction();
  tabDropTaken = true;
  //The program moves the tab after the end of the drag operation, not during the drag operation.
  QPointer<MainWindow> sourceGuard = source;
  QPointer<TabPage> pageGuard = page;
  if(source != this){
    QTimer::singleShot(0, this, [this, sourceGuard, pageGuard](){
      if(sourceGuard != nullptr && pageGuard != nullptr){ sourceGuard->movePageTo(pageGuard, this); }
    });
    return;
  }
  //The user dropped the tab on its own window.
  //If the drop is on the tab row, the program does nothing.
  //If the drop is not on the tab row, the tab becomes a new window.
  QPoint inRow = tabs->tabBar()->mapFrom(this, event->position().toPoint());
  QRect row = tabs->tabBar()->rect().adjusted(-10000, -40, 10000, 40);
  if(!row.contains(inRow)){
    QTimer::singleShot(0, this, [this, pageGuard](){
      if(pageGuard != nullptr && currentPage() == pageGuard){ detachCurrentTab(); }
    });
  }
}

// === PRIVATE SLOTS ===
void MainWindow::tabCloseRequested(int index){
  TabPage *page = pageAt(index);
  if(page == nullptr){ return; }
  if(page->isBusy() && !mayClose(1)){ return; }
  disconnect(page, nullptr, this, nullptr);
  tabs->removeTab(index);
  page->deleteLater();
  emit layoutChanged();
  if(tabs->count() == 0){ this->close(); }
}

void MainWindow::currentTabChanged(int){
  TabPage *page = currentPage();
  if(page == nullptr){ return; }
  updateTab(page);
  if(page->currentTerminal() != nullptr){ page->currentTerminal()->setFocus(); }
  emit layoutChanged();
}

void MainWindow::pageTitleChanged(){
  updateTab(qobject_cast<TabPage*>(sender()));
}

void MainWindow::pageSessionChanged(){
  updateTab(qobject_cast<TabPage*>(sender()));
  emit layoutChanged(); //A terminal changed its directory.
}

void MainWindow::pageFinished(){
  //The last terminal of a tab stopped.
  TabPage *page = qobject_cast<TabPage*>(sender());
  if(page == nullptr){ return; }
  int index = tabs->indexOf(page);
  if(index >= 0){ tabs->removeTab(index); }
  page->deleteLater();
  emit layoutChanged();
  if(tabs->count() == 0){ this->close(); }
}

void MainWindow::settingsChanged(QString key){
  if(key == "ssh/targets"){
    rebuildSshMenu();
    return;
  }
  tabStyle->setBranchColored(settings->showGitBranch() && settings->identityColors());
  tabs->tabBar()->update();
  for(int index = 0; index < tabs->count(); index++){
    if(pageAt(index) != nullptr){
      pageAt(index)->applySettings();
      updateTab(pageAt(index));
    }
  }
  updateClock();
}

void MainWindow::findRequested(QString text, bool backward, bool caseSensitive){
  TerminalWidget *terminal = currentTerminal();
  if(terminal == nullptr){ return; }
  findBar->showResult(terminal->findText(text, backward, caseSensitive));
}

void MainWindow::findBarClosed(){
  if(currentTerminal() != nullptr){ currentTerminal()->setFocus(); }
}

void MainWindow::historySearchRequested(QString text){
  HistorySearchDialog dialog(settings, text, this);
  dialog.exec();
  if(currentTerminal() != nullptr){ currentTerminal()->setFocus(); }
}

void MainWindow::updateClock(){
  clockLabel->setVisible(settings->showClock());
  if(settings->showClock()){ clockLabel->setText(QTime::currentTime().toString(settings->clockFormat())); }
}

// === PRIVATE ===
QAction* MainWindow::createAction(const QString &text, const QString &iconName, const QList<QKeySequence> &shortcuts, void (MainWindow::*slot)()){
  QAction *action = new QAction(text, this);
  if(!iconName.isEmpty()){ action->setIcon(QIcon::fromTheme(iconName)); }
  action->setShortcuts(shortcuts);
  connect(action, &QAction::triggered, this, slot);
  //The program adds the action to the window.
  //Then the shortcut operates at each position of the keyboard focus.
  this->addAction(action);
  return action;
}

QAction* MainWindow::createSeparator(){
  QAction *separator = new QAction(this);
  separator->setSeparator(true);
  return separator;
}

void MainWindow::updateTab(TabPage *page){
  if(page == nullptr){ return; }
  int index = tabs->indexOf(page);
  if(index < 0){ return; }
  QString title = page->title();
  if(title.isEmpty()){ title = tr("Terminal"); }
  tabs->setTabText(index, tabText(page));
  tabs->setTabToolTip(index, title);
  //The program marks a tab with a root terminal in the same way as the terminal itself.
  QColor textColor;
  if(settings->identityColors() && page->hasRootTerminal() && page->currentTerminal() != nullptr){
    textColor = page->currentTerminal()->terminalOptions().rootColor;
  }
  tabs->tabBar()->setTabTextColor(index, textColor);
  if(page == currentPage()){ this->setWindowTitle(title); }
}

QString MainWindow::tabText(TabPage *page) const{
  QString title = page->title();
  if(title.isEmpty()){ title = tr("Terminal"); }
  //The end of a title (the directory) gives more information than its start. Keep the end.
  if(title.length() > 32){ title = QString::fromUtf8("\xe2\x80\xa6") + title.right(31); }
  //This is the git branch of the directory of the current terminal.
  //The program finds it only for directories on this computer,
  //because the program cannot read the files of a remote host.
  TerminalWidget *terminal = page->currentTerminal();
  if(settings->showGitBranch() && terminal != nullptr && !terminal->sessionInfo()->isRemote()){
    QString branch = GitBranch::find(terminal->sessionInfo()->workingDirectory());
    if(!branch.isEmpty()){ title += QString(" [%1]").arg(branch); }
  }
  return title;
}

void MainWindow::rebuildSshMenu(){
  sshMenu->clear();
  const QStringList targets = settings->sshTargets();
  for(const QString &target : targets){
    QAction *action = sshMenu->addAction(target);
    connect(action, &QAction::triggered, this, [this, target](){ openSshTab(target); });
  }
  if(!targets.isEmpty()){ sshMenu->addSeparator(); }
  QAction *editAction = sshMenu->addAction(QIcon::fromTheme("configure"), tr("Edit SSH Targets..."));
  connect(editAction, &QAction::triggered, this, &MainWindow::showSshSettings);
}

QMimeData* MainWindow::tabMimeData(TabPage *page) const{
  QMimeData *data = new QMimeData();
  QString text = QString("%1 %2 %3").arg(QCoreApplication::applicationPid()).arg(windowNumber).arg(tabs->indexOf(page));
  data->setData(tabMimeType, text.toUtf8());
  return data;
}

void MainWindow::startTabDrag(){
  tabDragQueued = false;
  TabPage *page = currentPage();
  //The user released the button before this call. The program already did the work for the release.
  if(!tabPressed || page == nullptr){ return; }
  tabPressed = false;
  QTabBar *bar = tabs->tabBar();
  //The tab row moves the tab by itself at this time. Stop that movement first.
  QPoint onTab = bar->tabRect(tabs->indexOf(page)).center();
  QMouseEvent release(QEvent::MouseButtonRelease, onTab, bar->mapToGlobal(onTab), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
  QApplication::sendEvent(bar, &release);

  QDrag *drag = new QDrag(this);
  drag->setMimeData(tabMimeData(page));
  drag->setPixmap(bar->grab(bar->tabRect(tabs->indexOf(page))));
  QPointer<MainWindow> self = this;
  tabDropTaken = false;
  drag->exec(Qt::MoveAction);
  if(self == nullptr){ return; }
  //If the user dropped the tab on no terminal window, the tab becomes a new window.
  //If the drop is on a terminal window, dropEvent() of that window does the work.
  if(!tabDropTaken && currentPage() == page){ detachCurrentTab(); }
}

void MainWindow::rebuildMoveTabMenu(){
  moveTabMenu->clear();
  const QList<MainWindow*> others = otherWindows();
  for(MainWindow *other : others){
    //The name of a window is the text that its current tab shows.
    QString name = (other->currentPage() != nullptr) ? other->tabTextOf(other->currentPage()) : other->windowTitle();
    if(other->tabCount() > 1){ name = tr("%1 (%2 tabs)").arg(name).arg(other->tabCount()); }
    QAction *action = moveTabMenu->addAction(name);
    QPointer<MainWindow> target = other;
    connect(action, &QAction::triggered, this, [this, target](){ movePageTo(currentPage(), target); });
  }
  if(others.isEmpty()){
    moveTabMenu->addAction(tr("No Other Window"))->setEnabled(false);
  }
}

MainWindow* MainWindow::windowAt(const QPoint &screenPoint) const{
  //Wayland does not tell a program the position of its windows on the screen.
  if(QGuiApplication::platformName().startsWith("wayland")){ return nullptr; }
  //The point is in this window. This is not a drop on a different window,
  //although a different window can be below this window.
  if(this->frameGeometry().contains(screenPoint)){ return nullptr; }
  QList<MainWindow*> found;
  const QList<MainWindow*> others = otherWindows();
  for(MainWindow *other : others){
    if(!other->isMinimized() && other->frameGeometry().contains(screenPoint)){ found << other; }
  }
  if(found.isEmpty()){ return nullptr; }
  //Two or more windows are at the point, one on top of the other.
  //Use the top window if the system identifies it.
  MainWindow *top = qobject_cast<MainWindow*>(QApplication::topLevelAt(screenPoint));
  if(found.contains(top)){ return top; }
  return found.first();
}

void MainWindow::moveCurrentTab(int offset){
  int from = tabs->currentIndex();
  int to = from + offset;
  if(from < 0 || to < 0 || to >= tabs->count()){ return; }
  tabs->tabBar()->moveTab(from, to);
  emit layoutChanged();
}

void MainWindow::changeFontSize(int difference){
  TerminalWidget *terminal = currentTerminal();
  if(terminal == nullptr){ return; }
  TerminalOptions options = terminal->terminalOptions();
  if(difference == 0){
    //Set the font to the size from the settings again.
    options.font = TerminalFactory::options(settings, this->palette()).font;
  }else{
    int size = QFontInfo(options.font).pointSize();
    options.font.setPointSize(qMax(4, size + difference));
  }
  terminal->setTerminalOptions(options);
}

bool MainWindow::mayClose(int busyCount){
  if(!settings->confirmClose()){ return true; }
  QString question = (busyCount == 1)
      ? tr("A program is still running in this terminal. Close it anyway?")
      : tr("Programs are still running in %1 tabs. Close them anyway?").arg(busyCount);
  QMessageBox::StandardButton answer = QMessageBox::question(this, tr("Close Terminal"), question,
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
  return (answer == QMessageBox::Yes);
}
