//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "SessionManager.h"

#include "MainWindow.h"

SessionManager::SessionManager(Settings *programSettings, const SessionStore &sessionStore, QObject *parent) : QObject(parent){
  settings = programSettings;
  store = sessionStore;
  ended = false;
  //Many changes can occur one after the other, for example when the user moves
  //a handle or changes the size of a window. Save only after the changes stop.
  saveTimer = new QTimer(this);
  saveTimer->setSingleShot(true);
  saveTimer->setInterval(1000);
  connect(saveTimer, &QTimer::timeout, this, &SessionManager::saveNow);
}

void SessionManager::start(const QString &directory){
  if(settings->restoreSession()){
    SessionLayout layout = store.load();
    for(const WindowLayout &windowLayout : layout.windows){
      adopt(MainWindow::openWindow(settings, windowLayout));
    }
  }
  if(openWindows.isEmpty()){ openWindow(directory); }
}

MainWindow* SessionManager::openWindow(const QString &directory){
  MainWindow *window = MainWindow::openWindow(settings, directory);
  adopt(window);
  return window;
}

QList<MainWindow*> SessionManager::windows() const{
  return openWindows;
}

SessionLayout SessionManager::currentLayout() const{
  SessionLayout layout;
  for(MainWindow *window : openWindows){
    WindowLayout windowLayout = window->exportLayout();
    if(!windowLayout.tabs.isEmpty()){ layout.windows << windowLayout; }
  }
  return layout;
}

// === PUBLIC SLOTS ===
void SessionManager::saveNow(){
  saveTimer->stop();
  if(ended || !settings->restoreSession()){ return; }
  store.save(currentLayout());
}

void SessionManager::quit(){
  saveNow();
  //From this point, the saved file does not change while the windows close one after the other.
  ended = true;
  const QList<MainWindow*> all = openWindows;
  for(MainWindow *window : all){ window->close(); }
  //A window can stay open. This occurs when a program is in operation in the
  //window and the user does not confirm the close.
  //windowClosing() removed the other windows from the list.
  if(!openWindows.isEmpty()){
    ended = false;
    scheduleSave();
  }
}

// === PRIVATE SLOTS ===
void SessionManager::scheduleSave(){
  if(ended){ return; }
  saveTimer->start();
}

void SessionManager::windowOpened(MainWindow *window){
  adopt(window);
}

void SessionManager::windowClosing(MainWindow *window){
  if(!openWindows.contains(window)){ return; }
  if(ended){
    //The program is in the quit procedure. quit() saved all windows before this point.
    openWindows.removeAll(window);
    disconnect(window, nullptr, this, nullptr);
    return;
  }
  if(openWindows.count() == 1){
    //This is the last window, and the program stops. Keep this window for the next start.
    //But if the window is empty (its last shell stopped), do not keep it.
    saveNow();
    ended = true;
  }
  openWindows.removeAll(window);
  disconnect(window, nullptr, this, nullptr);
  if(!ended){
    //Other windows stay open. This window is not a part of the session now.
    saveNow();
  }
}

// === PRIVATE ===
void SessionManager::adopt(MainWindow *window){
  if(window == nullptr || openWindows.contains(window)){ return; }
  openWindows << window;
  ended = false;
  connect(window, &MainWindow::layoutChanged, this, &SessionManager::scheduleSave);
  connect(window, &MainWindow::windowOpened, this, &SessionManager::windowOpened);
  connect(window, &MainWindow::closing, this, &SessionManager::windowClosing);
  connect(window, &MainWindow::quitRequested, this, &SessionManager::quit);
  scheduleSave();
}
