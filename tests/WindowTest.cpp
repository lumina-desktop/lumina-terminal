//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include <QtTest>

#include <QDialogButtonBox>
#include <QPushButton>
#include <QSplitter>
#include <QTabBar>
#include <QTabWidget>

#include "ConfigDialog.h"
#include "MainWindow.h"
#include "SessionInfo.h"
#include "Settings.h"
#include "TabPage.h"
#include "TerminalWidget.h"

class WindowTest : public QObject{
	Q_OBJECT
private slots:
	void init();
	void cleanup();

	void pageStartsWithOneTerminal();
	void splitSameDirectionAddsNeighbor();
	void splitOtherDirectionNests();
	void closingCollapsesSplitters();
	void closingLastTerminalFinishesPage();
	void shellExitClosesItsTerminal();
	void splitStartsInSameDirectory();
	void focusMovesBetweenSplits();
	void settingsReachEveryTerminal();

	void windowTabs();
	void tabOrderAndSwitching();
	void detachMovesRunningTab();
	void lastTabClosesWindow();
	void draggingTabOutDetachesIt();
	void tabMovesToAnotherWindow();
	void lastTabMovedAwayClosesWindow();
	void tabDroppedOnAnotherWindowJoinsIt();
	void tabDragDataIsAcceptedByWindows();
	void seeThroughAppliesToOpenWindow();
	void shortcutsWorkFromTheTerminal();
	void fontSizeChangesForOneTerminal();
	void clockFollowsSettings();
	void rootTabIsMarked();
	void contextMenuHasWindowActions();
	void configDialogWritesSettings();

private:
	QTemporaryDir *settingsDirectory;
	Settings *settings;

	//The number of splitters below a page. The count includes the root splitter.
	int splitterCount(TabPage *page);
	bool waitForShell(TerminalWidget *terminal);
};

void WindowTest::init(){
  settingsDirectory = new QTemporaryDir();
  settings = new Settings(settingsDirectory->path() + "/test.conf");
  //The tests show no questions, and the shell starts in the plain way.
  settings->setConfirmClose(false);
}

void WindowTest::cleanup(){
  //A window deletes itself when it closes.
  const QWidgetList windows = QApplication::topLevelWidgets();
  for(QWidget *window : windows){ window->close(); }
  QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  QCoreApplication::processEvents();
  delete settings;
  delete settingsDirectory;
}

int WindowTest::splitterCount(TabPage *page){
  return page->findChildren<QSplitter*>().count();
}

bool WindowTest::waitForShell(TerminalWidget *terminal){
  return QTest::qWaitFor([terminal](){ return terminal->isIdle(); }, 5000);
}

void WindowTest::pageStartsWithOneTerminal(){
  TabPage page(settings, QDir::tempPath());
  QCOMPARE(page.terminals().count(), 1);
  QCOMPARE(page.currentTerminal(), page.terminals().first());
  QCOMPARE(splitterCount(&page), 1);
  QVERIFY(waitForShell(page.currentTerminal()));
  QVERIFY(!page.isBusy());
}

void WindowTest::splitSameDirectionAddsNeighbor(){
  TabPage page(settings, QDir::tempPath());
  page.resize(900, 500);
  page.show();
  TerminalWidget *first = page.currentTerminal();
  TerminalWidget *second = page.split(Qt::Horizontal);
  QVERIFY(second != nullptr);
  QCOMPARE(page.terminals().count(), 2);
  QCOMPARE(splitterCount(&page), 1);
  //Do one more split in the same direction.
  //There is still one splitter, and it has three children.
  page.split(Qt::Horizontal);
  QCOMPARE(page.terminals().count(), 3);
  QCOMPARE(splitterCount(&page), 1);
  QSplitter *root = page.findChild<QSplitter*>();
  QCOMPARE(root->count(), 3);
  QCOMPARE(root->orientation(), Qt::Horizontal);
  //The first terminal is on the left of the second terminal.
  QTRY_VERIFY(first->mapTo(&page, QPoint(0, 0)).x() < second->mapTo(&page, QPoint(0, 0)).x());
  QVERIFY(first->isVisible());
  QVERIFY(second->isVisible());
}

void WindowTest::splitOtherDirectionNests(){
  TabPage page(settings, QDir::tempPath());
  page.resize(900, 500);
  page.show();
  TerminalWidget *first = page.currentTerminal();
  TerminalWidget *right = page.split(Qt::Horizontal);
  //The right terminal is now the current terminal.
  //Split it into a top part and a bottom part.
  QCOMPARE(page.currentTerminal(), right);
  TerminalWidget *below = page.split(Qt::Vertical);
  QCOMPARE(page.terminals().count(), 3);
  QCOMPARE(splitterCount(&page), 2);
  QTRY_VERIFY(right->mapTo(&page, QPoint(0, 0)).y() < below->mapTo(&page, QPoint(0, 0)).y());
  //The two terminals are to the right of the first terminal.
  //The first terminal keeps the full height.
  QVERIFY(first->mapTo(&page, QPoint(0, 0)).x() < right->mapTo(&page, QPoint(0, 0)).x());
  QCOMPARE(right->mapTo(&page, QPoint(0, 0)).x(), below->mapTo(&page, QPoint(0, 0)).x());
  QVERIFY(first->height() > right->height());
  QVERIFY(first->isVisible() && right->isVisible() && below->isVisible());
}

void WindowTest::closingCollapsesSplitters(){
  TabPage page(settings, QDir::tempPath());
  page.resize(900, 500);
  page.show();
  TerminalWidget *first = page.currentTerminal();
  TerminalWidget *right = page.split(Qt::Horizontal);
  TerminalWidget *below = page.split(Qt::Vertical);
  QCOMPARE(splitterCount(&page), 2);
  QSignalSpy finishedSpy(&page, &TabPage::finished);
  //When one of the two nested terminals closes, the page removes the inner splitter.
  page.closeTerminal(below);
  QCOMPARE(page.terminals().count(), 2);
  QCOMPARE(splitterCount(&page), 1);
  QVERIFY(page.terminals().contains(first));
  QVERIFY(page.terminals().contains(right));
  QVERIFY(right->isVisible());
  //The closed terminal was the current terminal.
  //Its neighbor in the split becomes the current terminal.
  QCOMPARE(page.currentTerminal(), right);
  page.closeTerminal(right);
  QCOMPARE(page.terminals().count(), 1);
  QCOMPARE(page.currentTerminal(), first);
  QCOMPARE(finishedSpy.count(), 0);
  //It is possible to split the page again after this.
  QVERIFY(page.split(Qt::Vertical) != nullptr);
  QCOMPARE(page.terminals().count(), 2);
}

void WindowTest::closingLastTerminalFinishesPage(){
  TabPage page(settings, QDir::tempPath());
  QSignalSpy finishedSpy(&page, &TabPage::finished);
  page.closeCurrentTerminal();
  QCOMPARE(finishedSpy.count(), 1);
  QCOMPARE(page.terminals().count(), 0);
  QVERIFY(page.currentTerminal() == nullptr);
}

void WindowTest::shellExitClosesItsTerminal(){
  TabPage page(settings, QDir::tempPath());
  page.resize(900, 500);
  page.show();
  TerminalWidget *first = page.currentTerminal();
  TerminalWidget *second = page.split(Qt::Horizontal);
  QVERIFY(waitForShell(second));
  second->writeInput("exit\n");
  QTRY_COMPARE(page.terminals().count(), 1);
  QCOMPARE(page.currentTerminal(), first);
}

void WindowTest::splitStartsInSameDirectory(){
  QTemporaryDir directory;
  TabPage page(settings, directory.path());
  page.resize(900, 500);
  page.show();
  QVERIFY(waitForShell(page.currentTerminal()));
  TerminalWidget *second = page.split(Qt::Horizontal);
  QVERIFY(waitForShell(second));
  second->refreshSessionInfo();
  QCOMPARE(QDir(second->sessionInfo()->localDirectory()).canonicalPath(), QDir(directory.path()).canonicalPath());
}

void WindowTest::focusMovesBetweenSplits(){
  TabPage page(settings, QDir::tempPath());
  page.resize(900, 500);
  page.show();
  QVERIFY(QTest::qWaitForWindowActive(&page));
  TerminalWidget *left = page.currentTerminal();
  TerminalWidget *right = page.split(Qt::Horizontal);
  TerminalWidget *below = page.split(Qt::Vertical);
  QTRY_COMPARE(page.currentTerminal(), below);
  page.focusNeighbor(0, -1);
  QTRY_COMPARE(page.currentTerminal(), right);
  page.focusNeighbor(-1, 0);
  QTRY_COMPARE(page.currentTerminal(), left);
  //There is no terminal farther to the left. The focus stays on the same terminal.
  page.focusNeighbor(-1, 0);
  QCOMPARE(page.currentTerminal(), left);
  page.focusNeighbor(1, 0);
  QTRY_VERIFY(page.currentTerminal() == right || page.currentTerminal() == below);
}

void WindowTest::settingsReachEveryTerminal(){
  TabPage page(settings, QDir::tempPath());
  page.split(Qt::Horizontal);
  settings->setScrollbackLines(77);
  settings->setIdentityColors(false);
  page.applySettings();
  const QList<TerminalWidget*> terminals = page.terminals();
  for(TerminalWidget *terminal : terminals){
    QCOMPARE(terminal->terminalOptions().scrollbackLines, 77);
    QVERIFY(!terminal->terminalOptions().identityColors);
  }
}

void WindowTest::windowTabs(){
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  QCOMPARE(window->tabCount(), 1);
  QVERIFY(window->currentTerminal() != nullptr);
  //The window is approximately 80 columns wide.
  QVERIFY(window->width() >= window->currentTerminal()->sizeHint().width());
  window->newTab();
  QCOMPARE(window->tabCount(), 2);
  QCOMPARE(window->currentPage(), window->pageAt(1));
  window->splitLeftRight();
  window->splitTopBottom();
  QCOMPARE(window->currentPage()->terminals().count(), 3);
  QCOMPARE(window->pageAt(0)->terminals().count(), 1);
  window->closeCurrentTerminal();
  QCOMPARE(window->currentPage()->terminals().count(), 2);
}

void WindowTest::tabOrderAndSwitching(){
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  window->newTab();
  window->newTab();
  TabPage *first = window->pageAt(0);
  TabPage *third = window->pageAt(2);
  QCOMPARE(window->currentPage(), third);
  window->nextTab(); //The selection goes from the last tab to the first tab.
  QCOMPARE(window->currentPage(), first);
  window->previousTab();
  QCOMPARE(window->currentPage(), third);
  window->moveTabLeft();
  QCOMPARE(window->pageAt(1), third);
  QCOMPARE(window->currentPage(), third);
  window->moveTabRight();
  QCOMPARE(window->pageAt(2), third);
  window->moveTabRight(); //The tab is already the last tab. Nothing occurs.
  QCOMPARE(window->pageAt(2), third);
}

void WindowTest::detachMovesRunningTab(){
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  //The user cannot detach a tab that is the only tab of its window.
  QVERIFY(window->detachCurrentTab() == nullptr);
  window->newTab();
  TabPage *page = window->currentPage();
  TerminalWidget *terminal = page->currentTerminal();
  QVERIFY(waitForShell(terminal));
  terminal->writeInput("echo before-$((1+1))\n");
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->screenText().contains("before-2"); }, 5000));

  MainWindow *other = window->detachCurrentTab();
  QVERIFY(other != nullptr);
  QVERIFY(other != window);
  QCOMPARE(window->tabCount(), 1);
  QCOMPARE(other->tabCount(), 1);
  QCOMPARE(other->currentPage(), page);
  QCOMPARE(other->currentTerminal(), terminal);
  QVERIFY(other->isVisible());
  //The same shell is still in operation and keeps its text.
  QVERIFY(terminal->screenText().contains("before-2"));
  terminal->writeInput("echo after-$((2+2))\n");
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->screenText().contains("after-4"); }, 5000));
  //The actions of the new window have an effect on the tab.
  other->splitLeftRight();
  QCOMPARE(page->terminals().count(), 2);
}

void WindowTest::lastTabClosesWindow(){
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  QPointer<MainWindow> guard(window);
  window->newTab();
  TerminalWidget *terminal = window->currentTerminal();
  QVERIFY(waitForShell(terminal));
  terminal->writeInput("exit\n");
  QTRY_COMPARE(window->tabCount(), 1);
  QVERIFY(waitForShell(window->currentTerminal()));
  window->currentTerminal()->writeInput("exit\n");
  //The window closes and deletes itself.
  QTRY_VERIFY(guard.isNull());
}

void WindowTest::draggingTabOutDetachesIt(){
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  window->resize(900, 500);
  window->newTab();
  window->newTab();
  QCOMPARE(window->tabCount(), 3);
  QTabBar *bar = window->findChild<QTabWidget*>()->tabBar();
  TabPage *second = window->pageAt(1);
  QPoint onTab = bar->tabRect(1).center();

  //A click on a tab selects the tab and does nothing else.
  QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, onTab);
  QCOMPARE(window->currentPage(), second);
  QTest::qWait(50);
  QCOMPARE(window->tabCount(), 3);

  //When the user moves a tab a small distance in the tab row, the tab does not detach.
  QTest::mousePress(bar, Qt::LeftButton, Qt::NoModifier, onTab);
  QTest::mouseMove(bar, onTab + QPoint(5, 10));
  QTest::mouseRelease(bar, Qt::LeftButton, Qt::NoModifier, onTab + QPoint(5, 10));
  QTest::qWait(50);
  QCOMPARE(window->tabCount(), 3);

  //The user moves the tab far below the tab row and releases the button.
  //The tab becomes a separate window.
  int windowsBefore = 0;
  const QWidgetList before = QApplication::topLevelWidgets();
  for(QWidget *widget : before){
    if(qobject_cast<MainWindow*>(widget) != nullptr){ windowsBefore++; }
  }
  QTest::mousePress(bar, Qt::LeftButton, Qt::NoModifier, onTab);
  QTest::mouseMove(bar, onTab + QPoint(0, 150));
  QTest::mouseRelease(bar, Qt::LeftButton, Qt::NoModifier, onTab + QPoint(0, 150));
  QTRY_COMPARE(window->tabCount(), 2);
  MainWindow *other = nullptr;
  int windowsAfter = 0;
  const QWidgetList after = QApplication::topLevelWidgets();
  for(QWidget *widget : after){
    MainWindow *candidate = qobject_cast<MainWindow*>(widget);
    if(candidate == nullptr){ continue; }
    windowsAfter++;
    if(candidate != window){ other = candidate; }
  }
  QCOMPARE(windowsAfter, windowsBefore + 1);
  QVERIFY(other != nullptr);
  QCOMPARE(other->currentPage(), second);
}

void WindowTest::tabMovesToAnotherWindow(){
  MainWindow *first = MainWindow::openWindow(settings, QDir::tempPath());
  QMenu *moveMenu = nullptr;
  const QList<QMenu*> menus = first->findChildren<QMenu*>();
  for(QMenu *menu : menus){
    if(menu->title() == "Move Tab to Window"){ moveMenu = menu; }
  }
  QVERIFY(moveMenu != nullptr);
  //There is only one window. The tab cannot move to a different window.
  QVERIFY(first->otherWindows().isEmpty());
  emit moveMenu->aboutToShow();
  QCOMPARE(moveMenu->actions().count(), 1);
  QVERIFY(!moveMenu->actions().first()->isEnabled());

  first->newTab();
  TabPage *page = first->currentPage();
  TerminalWidget *terminal = page->currentTerminal();
  QVERIFY(waitForShell(terminal));
  terminal->writeInput("echo before-$((1+1))\n");
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->screenText().contains("before-2"); }, 5000));

  MainWindow *second = MainWindow::openWindow(settings, QDir::tempPath());
  QCOMPARE(first->otherWindows(), QList<MainWindow*>() << second);
  emit moveMenu->aboutToShow();
  QCOMPARE(moveMenu->actions().count(), 1);
  QVERIFY(moveMenu->actions().first()->isEnabled());

  //The user selects the window from the menu.
  //The tab moves to that window, and its shell stays in operation.
  moveMenu->actions().first()->trigger();
  QCOMPARE(first->tabCount(), 1);
  QCOMPARE(second->tabCount(), 2);
  QCOMPARE(second->currentPage(), page);
  QVERIFY(!second->tabTextOf(page).isEmpty());
  terminal->writeInput("echo after-$((2+2))\n");
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->screenText().contains("after-4"); }, 5000));
  QVERIFY(terminal->screenText().contains("before-2"));

  //The page is now a part of the second window.
  //The actions of the second window have an effect on the page.
  second->splitLeftRight();
  QCOMPARE(page->terminals().count(), 2);
}

void WindowTest::lastTabMovedAwayClosesWindow(){
  MainWindow *first = MainWindow::openWindow(settings, QDir::tempPath());
  MainWindow *second = MainWindow::openWindow(settings, QDir::tempPath());
  QPointer<MainWindow> firstGuard = first;
  TabPage *page = first->currentPage();
  first->movePageTo(page, second);
  QCOMPARE(second->tabCount(), 2);
  QCOMPARE(second->currentPage(), page);
  //The window that is now empty closes.
  QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  QTRY_VERIFY(firstGuard == nullptr);
  QVERIFY(second->otherWindows().isEmpty());
}

void WindowTest::tabDroppedOnAnotherWindowJoinsIt(){
  MainWindow *first = MainWindow::openWindow(settings, QDir::tempPath());
  first->setGeometry(0, 0, 600, 400);
  first->newTab();
  MainWindow *second = MainWindow::openWindow(settings, QDir::tempPath());
  second->setGeometry(700, 0, 600, 400);
  QTRY_COMPARE(second->geometry().left(), 700);
  QTabBar *bar = first->findChild<QTabWidget*>()->tabBar();
  TabPage *dragged = first->pageAt(1);
  QPoint onTab = bar->tabRect(1).center();
  //The user releases the button on the middle of the second window.
  QPoint drop = bar->mapFromGlobal(second->geometry().center());

  QTest::mousePress(bar, Qt::LeftButton, Qt::NoModifier, onTab);
  QTest::mouseMove(bar, drop);
  QTest::mouseRelease(bar, Qt::LeftButton, Qt::NoModifier, drop);
  QTRY_COMPARE(second->tabCount(), 2);
  QCOMPARE(first->tabCount(), 1);
  QCOMPARE(second->currentPage(), dragged);
  //The drop made no third window.
  QCOMPARE(first->otherWindows().count(), 1);
}

void WindowTest::tabDragDataIsAcceptedByWindows(){
  //The window system does the drag operation itself.
  //This function tests the two ends of the operation.
  MainWindow *first = MainWindow::openWindow(settings, QDir::tempPath());
  first->newTab();
  first->newTab();
  MainWindow *second = MainWindow::openWindow(settings, QDir::tempPath());
  TabPage *dragged = first->pageAt(1);
  QPointF middle(second->width() / 2, second->height() / 2);

  //A window does not accept data that is not a tab.
  QMimeData text;
  text.setText("hello");
  QDragEnterEvent textEnter(middle,Qt::MoveAction, &text, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(second, &textEnter);
  QVERIFY(!textEnter.isAccepted());

  //When the user drops a tab on a different window, the tab becomes a tab of that window.
  QMimeData *tabData = first->tabMimeData(dragged);
  QDragEnterEvent enter(middle,Qt::MoveAction, tabData, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(second, &enter);
  QVERIFY(enter.isAccepted());
  QDropEvent drop(middle, Qt::MoveAction, tabData, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(second, &drop);
  QVERIFY(drop.isAccepted());
  QTRY_COMPARE(second->tabCount(), 2);
  QCOMPARE(first->tabCount(), 2);
  QCOMPARE(second->currentPage(), dragged);
  delete tabData;

  //The user drops the tab back on the tab row of its own window. Nothing occurs.
  TabPage *stays = first->currentPage();
  tabData = first->tabMimeData(stays);
  //Qt gives a drop event to the widget that accepted the enter event before it.
  QPointF onRow(first->width() / 2, 5);
  QDragEnterEvent enterRow(onRow, Qt::MoveAction, tabData, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(first, &enterRow);
  QDropEvent dropOnRow(onRow, Qt::MoveAction, tabData, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(first, &dropOnRow);
  QVERIFY(dropOnRow.isAccepted());
  QTest::qWait(50);
  QCOMPARE(first->tabCount(), 2);
  QCOMPARE(first->otherWindows().count(), 1);

  //The user drops the tab on the terminal area of its own window.
  //The tab becomes a window.
  QPointF below(first->width() / 2, first->height() - 20);
  QDragEnterEvent enterBelow(below, Qt::MoveAction, tabData, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(first, &enterBelow);
  QDropEvent dropBelow(below, Qt::MoveAction, tabData, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(first, &dropBelow);
  QVERIFY(dropBelow.isAccepted());
  QTRY_COMPARE(first->tabCount(), 1);
  QCOMPARE(first->otherWindows().count(), 2);
  delete tabData;
}

void WindowTest::seeThroughAppliesToOpenWindow(){
  //The window opens while the option is off.
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  window->resize(600, 400);
  QVERIFY(waitForShell(window->currentTerminal()));
  QVERIFY(window->testAttribute(Qt::WA_TranslucentBackground));
  QPoint inTerminal(300, 300);
  QPoint inTabRow(300, 6);
  QImage picture = window->grab().toImage();
  QCOMPARE(picture.pixelColor(inTerminal).alpha(), 255);
  QCOMPARE(picture.pixelColor(inTabRow).alpha(), 255);

  //The option becomes on after the window opens.
  //The terminal of the open window becomes transparent, but the tab row stays opaque.
  settings->setOpacityEnabled(true);
  settings->setOpacity(0.5);
  QTRY_VERIFY(window->currentTerminal()->terminalOptions().opacity < 1.0);
  picture = window->grab().toImage();
  int alpha = picture.pixelColor(inTerminal).alpha();
  QVERIFY2(alpha > 110 && alpha < 145, qPrintable(QString::number(alpha)));
  QCOMPARE(picture.pixelColor(inTabRow).alpha(), 255);

  //The option becomes off again.
  settings->setOpacityEnabled(false);
  QTRY_COMPARE(window->currentTerminal()->terminalOptions().opacity, 1.0);
  picture = window->grab().toImage();
  QCOMPARE(picture.pixelColor(inTerminal).alpha(), 255);
}

void WindowTest::shortcutsWorkFromTheTerminal(){
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  QVERIFY(QTest::qWaitForWindowActive(window));
  //The test presses the keys while the terminal has the keyboard focus.
  QTest::keyClick(window->currentTerminal(), Qt::Key_T, Qt::ControlModifier | Qt::ShiftModifier);
  QTRY_COMPARE(window->tabCount(), 2);
  QTest::keyClick(window->currentTerminal(), Qt::Key_ParenLeft, Qt::ControlModifier | Qt::ShiftModifier);
  QTRY_COMPARE(window->currentPage()->terminals().count(), 2);
  QTest::keyClick(window->currentTerminal(), Qt::Key_ParenRight, Qt::ControlModifier | Qt::ShiftModifier);
  QTRY_COMPARE(window->currentPage()->terminals().count(), 3);
  QTest::keyClick(window->currentTerminal(), Qt::Key_Left, Qt::ShiftModifier);
  QTRY_COMPARE(window->currentPage(), window->pageAt(0));
  QTest::keyClick(window->currentTerminal(), Qt::Key_Right, Qt::ShiftModifier);
  QTRY_COMPARE(window->currentPage(), window->pageAt(1));
  QTest::keyClick(window->currentTerminal(), Qt::Key_W, Qt::ControlModifier | Qt::ShiftModifier);
  QTRY_COMPARE(window->currentPage()->terminals().count(), 2);
  //A normal key still goes to the shell.
  TerminalWidget *terminal = window->pageAt(0)->currentTerminal();
  window->previousTab();
  QVERIFY(waitForShell(terminal));
  QTest::keyClicks(terminal, "echo typed-$((3+3))");
  QTest::keyClick(terminal, Qt::Key_Return);
  QVERIFY(QTest::qWaitFor([terminal](){ return terminal->screenText().contains("typed-6"); }, 5000));
}

void WindowTest::fontSizeChangesForOneTerminal(){
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  window->splitLeftRight();
  TerminalWidget *changed = window->currentTerminal();
  TerminalWidget *untouched = nullptr;
  const QList<TerminalWidget*> terminals = window->currentPage()->terminals();
  for(TerminalWidget *terminal : terminals){
    if(terminal != changed){ untouched = terminal; }
  }
  int startSize = QFontInfo(changed->terminalOptions().font).pointSize();
  window->enlargeFont();
  window->enlargeFont();
  QCOMPARE(QFontInfo(changed->terminalOptions().font).pointSize(), startSize + 2);
  QCOMPARE(QFontInfo(untouched->terminalOptions().font).pointSize(), startSize);
  window->shrinkFont();
  QCOMPARE(QFontInfo(changed->terminalOptions().font).pointSize(), startSize + 1);
  window->resetFont();
  QCOMPARE(QFontInfo(changed->terminalOptions().font).pointSize(), startSize);
}

void WindowTest::clockFollowsSettings(){
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  QTabWidget *tabs = window->findChild<QTabWidget*>();
  QLabel *clock = qobject_cast<QLabel*>(tabs->cornerWidget(Qt::TopRightCorner));
  QVERIFY(clock != nullptr);
  QVERIFY(clock->isVisible());
  settings->setClockFormat("'time' HH");
  QVERIFY(clock->text().startsWith("time "));
  settings->setShowClock(false);
  QVERIFY(!clock->isVisible());
  settings->setShowClock(true);
  QVERIFY(clock->isVisible());
}

void WindowTest::rootTabIsMarked(){
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  QTabBar *bar = window->findChild<QTabWidget*>()->tabBar();
  TerminalWidget *terminal = window->currentTerminal();
  QColor rootColor = terminal->terminalOptions().rootColor;
  QVERIFY(waitForShell(terminal));
  QVERIFY(bar->tabTextColor(0) != rootColor);
  //A program reports that its user is root.
  //A shell with integration reports this in the same way.
  terminal->writeInput("sh -c 'printf \"\\033]1337;RemoteHost=root@farhost\\007ready-now\"; read word'\n");
  QVERIFY(QTest::qWaitFor([terminal](){
    terminal->refreshSessionInfo();
    return terminal->sessionInfo()->isRoot();
  }, 5000));
  QTRY_COMPARE(bar->tabTextColor(0), rootColor);
  terminal->writeInput("\n");
  QVERIFY(QTest::qWaitFor([terminal](){
    terminal->refreshSessionInfo();
    return !terminal->sessionInfo()->isRoot();
  }, 5000));
  QTRY_VERIFY(bar->tabTextColor(0) != rootColor);
}

void WindowTest::contextMenuHasWindowActions(){
  MainWindow *window = MainWindow::openWindow(settings, QDir::tempPath());
  //The window has an action for each of these names.
  //The test triggers the actions in the same way as the menu does.
  QStringList wanted = QStringList() << "New Tab" << "New Window" << "Split View Left/Right" << "Split View Top/Bottom"
      << "Close Terminal" << "Detach Tab" << "Clear Scrollback and Reset" << "Settings...";
  QStringList found;
  const QList<QAction*> actions = window->actions();
  for(QAction *action : actions){ found << action->text(); }
  for(const QString &name : wanted){ QVERIFY2(found.contains(name), qPrintable(name)); }
  for(QAction *action : actions){
    if(action->text() == "Split View Top/Bottom"){ action->trigger(); }
  }
  QCOMPARE(window->currentPage()->terminals().count(), 2);
}

void WindowTest::configDialogWritesSettings(){
  ConfigDialog dialog(settings);
  QSpinBox *scrollback = nullptr;
  const QList<QSpinBox*> spinBoxes = dialog.findChildren<QSpinBox*>();
  for(QSpinBox *box : spinBoxes){
    if(box->maximum() == 1000000){ scrollback = box; }
  }
  QVERIFY(scrollback != nullptr);
  QCOMPARE(scrollback->value(), 1000);
  scrollback->setValue(3000);
  QDialogButtonBox *buttons = dialog.findChild<QDialogButtonBox*>();
  //The dialog saves nothing before Apply.
  QCOMPARE(settings->scrollbackLines(), 1000);
  buttons->button(QDialogButtonBox::Apply)->click();
  QCOMPARE(settings->scrollbackLines(), 3000);
  //The system font stays selected. The dialog writes no font.
  QVERIFY(settings->fontFamily().isEmpty());
  QCOMPARE(settings->fontSize(), 0);
}

QTEST_MAIN(WindowTest)
#include "WindowTest.moc"
