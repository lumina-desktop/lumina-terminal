//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "TerminalWidget.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QFile>
#include <QFontInfo>
#include <QFontMetrics>
#include <QIcon>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QProcessEnvironment>
#include <QStringList>
#include <QStyleHints>
#include <QWheelEvent>

#include <pwd.h>
#include <unistd.h>

#include "Pty.h"
#include "SessionInfo.h"

//The characters that end a word for the double click selection.
static const QString wordSeparators = QString(" \t\"'`()[]{}<>|;,");

//This function gives the login shell of the user.
static QString userShell(){
  struct passwd *entry = getpwuid(getuid());
  if(entry != nullptr && entry->pw_shell != nullptr && entry->pw_shell[0] == '/'){
    return QFile::decodeName(entry->pw_shell);
  }
  QString fromEnvironment = qEnvironmentVariable("SHELL");
  if(fromEnvironment.startsWith('/')){ return fromEnvironment; }
  return "/bin/sh";
}

// === PUBLIC ===
TerminalWidget::TerminalWidget(QWidget *parent) : QWidget(parent){
  options = TerminalOptions::defaults(QApplication::palette());
  setup();
}

TerminalWidget::TerminalWidget(const TerminalOptions &startOptions, QWidget *parent) : QWidget(parent){
  options = startOptions;
  setup();
}

TerminalWidget::~TerminalWidget(){
}

TerminalOptions TerminalWidget::terminalOptions() const{
  return options;
}

void TerminalWidget::setTerminalOptions(const TerminalOptions &newOptions){
  options = newOptions;
  this->setAttribute(Qt::WA_OpaquePaintEvent, options.opacity >= 1.0);
  applyFont();
  applyPalette();
  updateBlinkTimer();
  engine->setScrollbackLimit(options.scrollbackLines);
  updateGridSize();
  this->update();
}

bool TerminalWidget::startShell(const QString &directory){
  QString program = options.shellProgram;
  if(program.isEmpty()){ program = userShell(); }
  QStringList arguments;
  QProcessEnvironment environment = programEnvironment();

  //Shell integration: bash and zsh load the script of the terminal and also the files of the user.
  //The terminal writes nothing to the home directory.
  QString scripts = options.shellIntegrationDirectory;
  QString shellName = program.section('/', -1);
  if(!scripts.isEmpty() && shellName == "bash" && QFile::exists(scripts + "/lumina-terminal.bash")){
    //The script reads the normal start files first, because --rcfile replaces them.
    arguments << "--rcfile" << scripts + "/lumina-terminal.bash";
    environment.insert("LUMINA_TERMINAL_LOAD_USER_FILES", "1");
  }else if(!scripts.isEmpty() && shellName == "zsh" && QFile::exists(scripts + "/zsh/.zshenv")){
    //zsh reads its start files from ZDOTDIR. The .zshenv of the terminal sets ZDOTDIR to its
    //initial value again and then reads the files of the user.
    if(environment.contains("ZDOTDIR")){ environment.insert("LUMINA_TERMINAL_USER_ZDOTDIR", environment.value("ZDOTDIR")); }
    environment.insert("ZDOTDIR", scripts + "/zsh");
  }
  return pty->start(program, arguments, directory, environment, engine->rows(), engine->columns());
}

bool TerminalWidget::startProgram(const QString &program, const QStringList &arguments, const QString &directory){
  return pty->start(program, arguments, directory, programEnvironment(), engine->rows(), engine->columns());
}

QProcessEnvironment TerminalWidget::programEnvironment() const{
  QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
  environment.insert("TERM", options.termName);
  environment.insert("COLORTERM", "truecolor");
  environment.insert("LUMINA_TERMINAL", "1"); //Scripts can read this variable to find the terminal that they run in.
  //The shell integration script reads this variable. The script then adds the git branch to the prompt.
  if(options.gitBranchInPrompt){ environment.insert("LUMINA_TERMINAL_GIT_PROMPT", "1"); }
  else{ environment.remove("LUMINA_TERMINAL_GIT_PROMPT"); }
  //These values belong to the terminal that started this program itself.
  environment.remove("WINDOWID");
  environment.remove("COLUMNS");
  environment.remove("LINES");
  environment.remove("TERMCAP");
  return environment;
}

SessionInfo* TerminalWidget::sessionInfo() const{
  return session;
}

QString TerminalWidget::currentDirectory() const{
  return session->workingDirectory();
}

int TerminalWidget::promptRow() const{
  if(!promptKnown){ return -1; }
  qint64 row = promptStart.line - engine->droppedLineCount() - engine->scrollbackCount();
  if(row < 0 || row >= engine->rows()){ return -1; }
  return static_cast<int>(row);
}

void TerminalWidget::setInitialInput(const QByteArray &bytes){
  initialInput = bytes;
}

void TerminalWidget::refreshSessionInfo(){
  sessionTimer->stop();
  if(!pty->isRunning()){ return; }
  //The output stopped and the shell waits. This shows that the shell printed its first prompt.
  if(!initialInput.isEmpty() && isIdle() && engine->scrollbackCount() + engine->cursorRow() + engine->cursorColumn() > 0){
    QByteArray bytes = initialInput;
    initialInput.clear();
    pty->write(bytes);
  }
  qint64 shellId = pty->processId();
  qint64 foregroundId = pty->foregroundProcessGroup();
  ProcessDetails shell = ProcessInfo::details(shellId);
  ProcessDetails foreground = shell;
  if(foregroundId > 0 && foregroundId != shellId){ foreground = ProcessInfo::details(foregroundId); }
  QString cursorLine = engine->lineText(engine->scrollbackCount() + engine->cursorRow());
  session->update(shell, foreground, cursorLine);
}

void TerminalWidget::writeInput(const QByteArray &bytes){
  pty->write(bytes);
}

bool TerminalWidget::isIdle() const{
  if(!pty->isRunning()){ return false; }
  return (pty->foregroundProcessGroup() == pty->processId());
}

QString TerminalWidget::title() const{
  return engine->title();
}

QString TerminalWidget::screenText() const{
  QStringList lines;
  int firstLine = engine->scrollbackCount();
  for(int row = 0; row < engine->rows(); row++){ lines << engine->lineText(firstLine + row); }
  return lines.join("\n");
}

bool TerminalWidget::hasSelection() const{
  return selectionActive;
}

QString TerminalWidget::selectedText() const{
  if(!selectionActive){ return QString(); }
  TextPosition first;
  TextPosition last;
  selectionRange(first, last);
  TextPosition end = last;
  end.column = last.column + 1; //textBetween() stops before its end column.
  return textBetween(first, end);
}

QSize TerminalWidget::sizeHint() const{
  int width = 80 * cellWidth + 2 * margin + scrollBar->sizeHint().width();
  int height = 24 * cellHeight + 2 * margin;
  return QSize(width, height);
}

// === PUBLIC SLOTS ===
void TerminalWidget::copySelection(){
  if(!selectionActive){ return; }
  QApplication::clipboard()->setText(selectedText(), QClipboard::Clipboard);
}

void TerminalWidget::paste(){
  pasteFrom(QClipboard::Clipboard);
}

void TerminalWidget::pasteSelection(){
  pasteFrom(QClipboard::Selection);
}

void TerminalWidget::scrollToBottom(){
  if(scrollOffset == 0){ return; }
  scrollOffset = 0;
  updateScrollBar();
  this->update();
}

void TerminalWidget::clearScrollbackAndReset(){
  clearSelection();
  promptKnown = false;
  engine->reset();
  engine->clearScrollback();
  scrollOffset = 0;
  updateScrollBar();
  this->update();
  //Form feed (Ctrl+L) makes a shell draw its prompt on the empty screen.
  //The widget does not send it to a program that runs, because the program can use that key for any function.
  if(isIdle()){ pty->write(QByteArray("\x0c")); }
}

void TerminalWidget::setContextMenuActions(const QList<QAction*> &actions){
  contextMenuActions = actions;
}

bool TerminalWidget::findText(const QString &text, bool backward, bool caseSensitive){
  if(text.isEmpty()){ return false; }
  Qt::CaseSensitivity sensitivity = caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
  int lineCount = engine->lineCount();
  qint64 dropped = engine->droppedLineCount();

  //Find the start position. It is after the last match, or at the end that the search moves away from.
  bool continued = (findHasMatch && text == lastFindText && findLine - dropped >= 0 && findLine - dropped < lineCount);
  lastFindText = text;
  int startLine = backward ? lineCount - 1 : 0;
  if(continued){ startLine = static_cast<int>(findLine - dropped); }

  //There are two rounds. The first round goes from the start position to the end.
  //The second round goes through all the lines one more time.
  for(int round = 0; round < 2; round++){
    bool useIndex = (round == 0 && continued);
    int line = (round == 0) ? startLine : (backward ? lineCount - 1 : 0);
    while(line >= 0 && line < lineCount){
      QVector<int> columns;
      QString lineText = engine->lineText(line, columns);
      int index = -1;
      if(backward){
        //Find a match that starts before the last match, or a match at any position in the line.
        int from = (useIndex && line == startLine) ? findIndex - 1 : lineText.length();
        if(from >= 0){ index = lineText.lastIndexOf(text, from, sensitivity); }
      }else{
        int from = (useIndex && line == startLine) ? findIndex + 1 : 0;
        index = lineText.indexOf(text, from, sensitivity);
      }
      if(index >= 0){
        findHasMatch = true;
        findLine = line + dropped;
        findIndex = index;
        selectMatch(line, columns[index], columns[index + text.length() - 1]);
        return true;
      }
      line += backward ? -1 : 1;
    }
    if(!continued){ break; } //The first round included all the lines.
  }
  findHasMatch = false;
  clearSelection();
  return false;
}

void TerminalWidget::setActiveIndicator(bool shown){
  if(activeIndicator == shown){ return; }
  activeIndicator = shown;
  this->update();
}

// === PROTECTED ===
void TerminalWidget::paintEvent(QPaintEvent *event){
  QPainter painter(this);
  QColor background = options.background;
  if(options.opacity < 1.0){
    //Replace the pixels and do not blend them, so that the window behind the terminal stays visible.
    background.setAlphaF(options.opacity);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
  }
  painter.fillRect(event->rect(), background);
  painter.setCompositionMode(QPainter::CompositionMode_SourceOver);

  //Paint only the rows in the area that needs a repaint.
  int firstRow = qMax(0, (event->rect().top() - margin) / cellHeight);
  int lastRow = qMin(engine->rows() - 1, (event->rect().bottom() - margin) / cellHeight);
  for(int row = firstRow; row <= lastRow; row++){ paintRow(painter, row); }

  //A terminal that is root gets a frame around its text area.
  if(options.identityColors && session->isRoot()){
    int frameWidth = 2;
    int areaWidth = this->width() - scrollBar->width();
    int areaHeight = this->height();
    painter.fillRect(0, 0, areaWidth, frameWidth, options.rootColor);
    painter.fillRect(0, areaHeight - frameWidth, areaWidth, frameWidth, options.rootColor);
    painter.fillRect(0, 0, frameWidth, areaHeight, options.rootColor);
    painter.fillRect(areaWidth - frameWidth, 0, frameWidth, areaHeight, options.rootColor);
  }
  //The active terminal of a split view gets a bar along its top edge.
  if(activeIndicator){
    painter.fillRect(0, 0, this->width() - scrollBar->width(), 2, options.selectionBackground);
  }
}

void TerminalWidget::resizeEvent(QResizeEvent *){
  int barWidth = scrollBar->sizeHint().width();
  scrollBar->setGeometry(this->width() - barWidth, 0, barWidth, this->height());
  updateGridSize();
}

void TerminalWidget::keyPressEvent(QKeyEvent *event){
  int key = event->key();
  Qt::KeyboardModifiers modifiers = event->modifiers();
  bool shift = modifiers & Qt::ShiftModifier;
  bool control = modifiers & Qt::ControlModifier;

  //The terminal uses these keys itself.
  if(control && shift && key == Qt::Key_C){ copySelection(); return; }
  if(control && shift && key == Qt::Key_V){ paste(); return; }
  if(shift && !control && key == Qt::Key_Insert){ pasteSelection(); return; }
  if(shift && !control && !engine->alternateScreen()){
    if(key == Qt::Key_PageUp){ scrollLines(engine->rows() - 1); return; }
    if(key == Qt::Key_PageDown){ scrollLines(-(engine->rows() - 1)); return; }
    if(key == Qt::Key_Up){ scrollLines(1); return; }
    if(key == Qt::Key_Down){ scrollLines(-1); return; }
  }

  //The user pressed Enter at a shell prompt. Record the command for the history.
  //With shell integration, the shell reports the command itself (OSC 133). That report is more accurate.
  if((key == Qt::Key_Return || key == Qt::Key_Enter) && !promptKnown && !engine->alternateScreen()){
    QString line = engine->lineText(engine->scrollbackCount() + engine->cursorRow());
    PromptMatch prompt = SessionInfo::matchPrompt(line);
    if(prompt.valid){
      QString command = line.mid(prompt.markPosition + 1).trimmed();
      if(!command.isEmpty()){ emit commandEntered(command); }
    }
  }

  //For special keys, the emulator knows the code that the program expects.
  if(engine->sendKey(key, modifiers)){
    scrollToBottom();
    return;
  }
  //These are the text keys.
  QByteArray bytes = bytesForKey(event);
  if(!bytes.isEmpty()){
    pty->write(bytes);
    scrollToBottom();
    return;
  }
  QWidget::keyPressEvent(event);
}

void TerminalWidget::inputMethodEvent(QInputMethodEvent *event){
  //This is text that an input method composed (dead keys, Asian languages).
  if(!event->commitString().isEmpty()){
    pty->write(event->commitString().toUtf8());
    scrollToBottom();
  }
  event->accept();
}

void TerminalWidget::mousePressEvent(QMouseEvent *event){
  QPoint point = event->position().toPoint();
  if(mouseGoesToProgram(event->modifiers())){
    engine->sendMouseMove(rowAt(point), columnAt(point), event->modifiers());
    engine->sendMouseButton(mouseButtonNumber(event->button()), true, event->modifiers());
    return;
  }
  if(event->button() == Qt::LeftButton){
    bool tripleClick = doubleClickTimer.isValid() && doubleClickTimer.elapsed() < QApplication::styleHints()->mouseDoubleClickInterval();
    doubleClickTimer.invalidate();
    if(tripleClick){
      selectLineAt(positionAt(point));
      return;
    }
    clearSelection();
    selectionAnchor = positionAt(point);
    selectionEnd = selectionAnchor;
    selecting = true;
  }else if(event->button() == Qt::MiddleButton){
    pasteSelection();
  }
}

void TerminalWidget::mouseMoveEvent(QMouseEvent *event){
  QPoint point = event->position().toPoint();
  if(mouseGoesToProgram(event->modifiers())){
    engine->sendMouseMove(rowAt(point), columnAt(point), event->modifiers());
    return;
  }
  if(!selecting){ return; }
  TextPosition position = positionAt(point);
  bool moved = (position.line != selectionAnchor.line || position.column != selectionAnchor.column);
  if(!moved && !selectionActive){ return; } //A click without movement selects nothing.
  selectionEnd = position;
  selectionActive = true;
  this->update();
  //If the user drags past the top or bottom edge, continue to scroll in that direction.
  lastDragPoint = point;
  bool outside = (point.y() < 0 || point.y() >= this->height());
  if(outside && !autoScrollTimer->isActive()){ autoScrollTimer->start(); }
  else if(!outside){ autoScrollTimer->stop(); }
}

void TerminalWidget::mouseReleaseEvent(QMouseEvent *event){
  if(mouseGoesToProgram(event->modifiers()) && !selecting){
    engine->sendMouseButton(mouseButtonNumber(event->button()), false, event->modifiers());
    return;
  }
  if(event->button() == Qt::LeftButton){
    selecting = false;
    autoScrollTimer->stop();
    copySelectionToMouseClipboard();
  }
}

void TerminalWidget::mouseDoubleClickEvent(QMouseEvent *event){
  if(mouseGoesToProgram(event->modifiers())){
    //The program receives a second press.
    mousePressEvent(event);
    return;
  }
  if(event->button() != Qt::LeftButton){ return; }
  selectWordAt(positionAt(event->position().toPoint()));
  doubleClickTimer.start(); //A third click before the timer expires selects the line.
}

void TerminalWidget::wheelEvent(QWheelEvent *event){
  wheelRemainder += event->angleDelta().y();
  int steps = wheelRemainder / 120;
  wheelRemainder -= steps * 120;
  if(steps == 0){ return; }
  int count = qAbs(steps);

  if(event->modifiers() & Qt::ControlModifier){
    //When the user holds Ctrl, the wheel changes the font size.
    //Forward makes the font larger. Backward makes the font smaller.
    TerminalOptions options = terminalOptions();
    int size = QFontInfo(options.font).pointSize();
    options.font.setPointSize(qMax(4, size + steps));
    setTerminalOptions(options);
    return;
  }
  if(mouseGoesToProgram(event->modifiers())){
    QPoint point = event->position().toPoint();
    engine->sendMouseMove(rowAt(point), columnAt(point), event->modifiers());
    for(int step = 0; step < count; step++){
      engine->sendMouseButton(steps > 0 ? 4 : 5, true, event->modifiers());
    }
    return;
  }
  if(engine->alternateScreen()){
    //Full screen programs have no scrollback. For these programs, the wheel moves their cursor.
    for(int step = 0; step < count * 3; step++){
      engine->sendKey(steps > 0 ? Qt::Key_Up : Qt::Key_Down, Qt::NoModifier);
    }
    return;
  }
  scrollLines(steps * 3);
}

void TerminalWidget::contextMenuEvent(QContextMenuEvent *event){
  if(mouseGoesToProgram(event->modifiers())){ return; } //The program received the right click.
  QMenu menu(this);
  QAction *copyAction = menu.addAction(QIcon::fromTheme("edit-copy"), tr("Copy"));
  copyAction->setEnabled(selectionActive);
  QAction *pasteAction = menu.addAction(QIcon::fromTheme("edit-paste"), tr("Paste"));
  if(!contextMenuActions.isEmpty()){
    menu.addSeparator();
    menu.addActions(contextMenuActions);
  }
  QAction *chosen = menu.exec(event->globalPos());
  if(chosen == nullptr){ return; }
  if(chosen == copyAction){ copySelection(); }
  else if(chosen == pasteAction){ paste(); }
}

void TerminalWidget::focusInEvent(QFocusEvent *event){
  emit focused();
  engine->setFocus(true);
  cursorBlinkOn = true;
  updateBlinkTimer();
  updateRows(engine->cursorRow() + scrollOffset, engine->cursorRow() + scrollOffset);
  QWidget::focusInEvent(event);
}

void TerminalWidget::focusOutEvent(QFocusEvent *event){
  engine->setFocus(false);
  blinkTimer->stop();
  cursorBlinkOn = true;
  updateRows(engine->cursorRow() + scrollOffset, engine->cursorRow() + scrollOffset);
  QWidget::focusOutEvent(event);
}

bool TerminalWidget::focusNextPrevChild(bool){
  //The Tab key belongs to the program. It does not move the keyboard focus.
  return false;
}

// === PRIVATE SLOTS ===
void TerminalWidget::autoScrollSelection(){
  if(!selecting){ autoScrollTimer->stop(); return; }
  scrollLines(lastDragPoint.y() < 0 ? 1 : -1);
  selectionEnd = positionAt(lastDragPoint);
  selectionActive = true;
  this->update();
}

void TerminalWidget::blinkCursor(){
  cursorBlinkOn = !cursorBlinkOn;
  updateRows(engine->cursorRow() + scrollOffset, engine->cursorRow() + scrollOffset);
}

void TerminalWidget::programOutput(QByteArray bytes){
  emit outputReceived(bytes);
  engine->processOutput(bytes);
  //Examine the processes after the output stops for a moment (a command ended or started).
  sessionTimer->start();
}

void TerminalWidget::titleReceived(QString title){
  qint64 foregroundId = pty->foregroundProcessGroup();
  if(foregroundId <= 0){ foregroundId = pty->processId(); }
  session->handleTitle(title, foregroundId);
}

void TerminalWidget::sessionChanged(){
  this->update(); //The root frame and the identity colors depend on the session.
  emit sessionInfoChanged();
}

void TerminalWidget::oscReceived(int command, QByteArray payload){
  if(command == 133){
    //These are the prompt marks. A = the prompt starts here. B = the prompt ends here.
    char kind = payload.isEmpty() ? '\0' : payload.at(0);
    if(kind == 'A'){
      promptStart = cursorPosition();
      inputStart = promptStart;
      promptKnown = true;
    }else if(kind == 'B'){
      inputStart = cursorPosition();
    }else if(kind == 'C'){
      //A command runs now. There is no prompt until the next "A".
      //The text between the end of the prompt and this position is the command.
      if(promptKnown){
        QString command = textBetween(inputStart, cursorPosition()).trimmed();
        if(!command.isEmpty()){ emit commandEntered(command); }
      }
      promptKnown = false;
    }
    return;
  }
  qint64 foregroundId = pty->foregroundProcessGroup();
  if(foregroundId <= 0){ foregroundId = pty->processId(); }
  session->handleOsc(command, payload, foregroundId);
}

void TerminalWidget::rowsDamaged(int firstRow, int lastRow, bool contentScrolled){
  if(selectionActive && !contentScrolled){
    //The program changed text. A selection that includes this text is not valid now.
    TextPosition first;
    TextPosition last;
    selectionRange(first, last);
    qint64 screenStart = engine->scrollbackCount() + engine->droppedLineCount();
    if(first.line <= screenStart + lastRow && last.line >= screenStart + firstRow){ clearSelection(); }
  }
  updateRows(firstRow + scrollOffset, lastRow + scrollOffset);
}

void TerminalWidget::scrollbackChanged(int pushedLines){
  //While the user reads old lines, keep the same lines in view.
  if(scrollOffset > 0){ scrollOffset += pushedLines; }
  scrollOffset = qBound(0, scrollOffset, engine->scrollbackCount());
  updateScrollBar();
  if(scrollOffset > 0){ this->update(); }
}

void TerminalWidget::cursorMoved(){
  cursorBlinkOn = true; //A cursor that moves is always visible.
  updateRows(lastCursorRow + scrollOffset, lastCursorRow + scrollOffset);
  lastCursorRow = engine->cursorRow();
  updateRows(lastCursorRow + scrollOffset, lastCursorRow + scrollOffset);
}

void TerminalWidget::scrollBarMoved(int value){
  scrollOffset = scrollBar->maximum() - value;
  this->update();
}

// === PRIVATE ===
void TerminalWidget::setup(){
  margin = 4; //This is the space for the root frame (2 pixels) and a small space before the text.
  scrollOffset = 0;
  wheelRemainder = 0;
  lastCursorRow = 0;
  selectionActive = false;
  selecting = false;

  engine = new VTermEngine(24, 80, options.scrollbackLines, this);
  pty = new Pty(this);
  scrollBar = new QScrollBar(Qt::Vertical, this);
  scrollBar->setCursor(Qt::ArrowCursor);
  session = new SessionInfo(this);
  sessionTimer = new QTimer(this);
  sessionTimer->setSingleShot(true);
  sessionTimer->setInterval(150);
  promptKnown = false;
  findHasMatch = false;
  findLine = 0;
  findIndex = 0;
  activeIndicator = false;
  cursorBlinkOn = true;
  autoScrollTimer = new QTimer(this);
  autoScrollTimer->setInterval(50);
  connect(autoScrollTimer, &QTimer::timeout, this, &TerminalWidget::autoScrollSelection);
  blinkTimer = new QTimer(this);
  blinkTimer->setInterval(600);
  connect(blinkTimer, &QTimer::timeout, this, &TerminalWidget::blinkCursor);
  connect(sessionTimer, &QTimer::timeout, this, &TerminalWidget::refreshSessionInfo);
  connect(session, &SessionInfo::changed, this, &TerminalWidget::sessionChanged);
  connect(engine, &VTermEngine::titleChanged, this, &TerminalWidget::titleReceived);
  connect(engine, &VTermEngine::oscReceived, this, &TerminalWidget::oscReceived);

  this->setFocusPolicy(Qt::StrongFocus);
  this->setAttribute(Qt::WA_InputMethodEnabled, true);
  this->setAttribute(Qt::WA_OpaquePaintEvent, options.opacity >= 1.0);
  this->setMouseTracking(true); //Programs can request mouse movement without a button.
  this->setCursor(Qt::IBeamCursor);

  connect(pty, &Pty::dataReceived, this, &TerminalWidget::programOutput);
  connect(pty, &Pty::finished, this, &TerminalWidget::finished);
  connect(engine, &VTermEngine::bytesForProgram, this, [this](QByteArray bytes){ pty->write(bytes); });
  connect(engine, &VTermEngine::rowsDamaged, this, &TerminalWidget::rowsDamaged);
  connect(engine, &VTermEngine::scrollbackChanged, this, &TerminalWidget::scrollbackChanged);
  connect(engine, &VTermEngine::cursorMoved, this, &TerminalWidget::cursorMoved);
  connect(engine, &VTermEngine::titleChanged, this, &TerminalWidget::titleChanged);
  connect(engine, &VTermEngine::bell, this, &TerminalWidget::bell);
  connect(scrollBar, &QScrollBar::valueChanged, this, &TerminalWidget::scrollBarMoved);

  applyFont();
  applyPalette();
  updateScrollBar();
}

void TerminalWidget::applyPalette(){
  for(int index = 0; index < 16; index++){
    if(options.palette[index].isValid()){ engine->setPaletteColor(index, options.palette[index].rgb()); }
  }
}

void TerminalWidget::applyFont(){
  QFont base = options.font;
  base.setStyleHint(QFont::Monospace);
  base.setFixedPitch(true);
  base.setKerning(false);
  for(int index = 0; index < 4; index++){
    fonts[index] = base;
    fonts[index].setBold(index == 1 || index == 3);
    fonts[index].setItalic(index == 2 || index == 3);
  }
  QFontMetrics metrics(base);
  cellWidth = qMax(1, metrics.horizontalAdvance(QLatin1Char('M')));
  cellHeight = qMax(1, metrics.height());
  fontAscent = metrics.ascent();
}

void TerminalWidget::updateGridSize(){
  int usableWidth = this->width() - scrollBar->sizeHint().width() - 2 * margin;
  int usableHeight = this->height() - 2 * margin;
  int columns = qMax(2, usableWidth / cellWidth);
  int rows = qMax(1, usableHeight / cellHeight);
  clearPromptBeforeResize(columns);
  engine->resize(rows, columns);
  pty->resize(rows, columns, columns * cellWidth, rows * cellHeight);
  scrollOffset = qBound(0, scrollOffset, engine->scrollbackCount());
  updateScrollBar();
  this->update();
}

void TerminalWidget::clearPromptBeforeResize(int newColumns){
  //When the terminal becomes narrower than the prompt line, the emulator wraps that line
  //onto two rows. The shell does not know this. It draws its prompt again at the cursor
  //position and leaves parts of the old prompt on the screen. To prevent that, the widget
  //erases the prompt line first. Then the shell draws onto an empty line.
  if(newColumns >= engine->columns() || engine->alternateScreen() || !pty->isRunning()){ return; }
  int cursorRow = engine->cursorRow();
  int firstLine = engine->scrollbackCount();

  //Find the start of the prompt. Shell integration gives the accurate position.
  //Without shell integration, use the cursor line when that line has the form of a prompt.
  int startRow = -1;
  int markedRow = promptRow();
  if(markedRow >= 0 && markedRow <= cursorRow){ startRow = markedRow; }
  else if(SessionInfo::matchPrompt(engine->lineText(firstLine + cursorRow)).valid){ startRow = cursorRow; }
  if(startRow < 0){ return; }

  //Continue only when a line of the prompt is too long for the new width.
  bool tooLong = false;
  for(int row = startRow; row <= cursorRow; row++){
    if(engine->lineText(firstLine + row).length() >= newColumns){ tooLong = true; }
  }
  if(!tooLong){ return; }
  //Move to the start of the prompt and erase from there to the end of the screen.
  engine->processOutput(QString("\x1b[%1;1H\x1b[J").arg(startRow + 1).toLatin1());
}

void TerminalWidget::updateScrollBar(){
  scrollBar->blockSignals(true);
  scrollBar->setRange(0, engine->scrollbackCount());
  scrollBar->setPageStep(engine->rows());
  scrollBar->setValue(engine->scrollbackCount() - scrollOffset);
  scrollBar->blockSignals(false);
}

void TerminalWidget::scrollLines(int lines){
  int newOffset = qBound(0, scrollOffset + lines, engine->scrollbackCount());
  if(newOffset == scrollOffset){ return; }
  scrollOffset = newOffset;
  updateScrollBar();
  this->update();
}

void TerminalWidget::updateRows(int firstRow, int lastRow){
  firstRow = qMax(0, firstRow);
  lastRow = qMin(engine->rows() - 1, lastRow);
  if(lastRow < firstRow){ return; }
  this->update(0, margin + firstRow * cellHeight, this->width(), (lastRow - firstRow + 1) * cellHeight);
}

void TerminalWidget::paintRow(QPainter &painter, int row){
  int columns = engine->columns();
  int line = firstVisibleLine() + row;
  qint64 stableLine = line + engine->droppedLineCount();
  int top = margin + row * cellHeight;
  QRgb defaultForeground = options.foreground.rgb();
  QRgb defaultBackground = options.background.rgb();

  bool cursorInRow = (scrollOffset == 0 && engine->cursorVisible() && row == engine->cursorRow() && cursorBlinkOn);
  int cursorColumn = engine->cursorColumn();
  bool blockCursor = (cursorInRow && this->hasFocus() && engine->cursorShape() == VTermEngine::BlockCursor);

  rowCells.resize(columns);
  rowForeground.resize(columns);

  for(int column = 0; column < columns; column++){ rowCells[column] = engine->cell(line, column); }
  findIdentityColors(columns);

  //Paint all the backgrounds first and then all the text, because a glyph can extend into the next cell.
  for(int column = 0; column < columns; column++){
    const TerminalCell &cell = rowCells[column];
    if(cell.width == 0){ continue; }
    QRgb foreground = cell.defaultForeground ? defaultForeground : cell.foreground;
    QRgb background = cell.defaultBackground ? defaultBackground : cell.background;
    if(rowIdentity[column] != 0){ foreground = rowIdentity[column]; }
    bool fill = !cell.defaultBackground;
    if(cell.reverse){
      qSwap(foreground, background);
      fill = true;
    }
    if(selectionActive && isSelected(stableLine, column)){
      foreground = options.selectionForeground.rgb();
      background = options.selectionBackground.rgb();
      fill = true;
    }
    if(blockCursor && column == cursorColumn){
      foreground = defaultBackground;
      background = defaultForeground;
      fill = true;
    }
    rowForeground[column] = foreground;
    if(fill){
      painter.fillRect(margin + column * cellWidth, top, cellWidth * cell.width, cellHeight, QColor(background));
    }
  }

  int currentFont = -1;
  for(int column = 0; column < columns; column++){
    const TerminalCell &cell = rowCells[column];
    if(cell.width == 0 || cell.conceal){ continue; }
    bool hasText = (!cell.text.isEmpty() && cell.text != QLatin1String(" "));
    if(!hasText && !cell.underline && !cell.strike){ continue; }
    int left = margin + column * cellWidth;
    QColor color(rowForeground[column]);
    if(hasText){
      int wantedFont = (cell.bold ? 1 : 0) + (cell.italic ? 2 : 0);
      if(wantedFont != currentFont){
        painter.setFont(fonts[wantedFont]);
        currentFont = wantedFont;
      }
      painter.setPen(color);
      painter.drawText(left, top + fontAscent, cell.text);
    }
    if(cell.underline){ painter.fillRect(left, top + fontAscent + 1, cellWidth * cell.width, 1, color); }
    if(cell.strike){ painter.fillRect(left, top + cellHeight / 2, cellWidth * cell.width, 1, color); }
  }

  //The widget draws these cursor shapes on top of the text.
  if(cursorInRow && !blockCursor){
    int left = margin + cursorColumn * cellWidth;
    if(!this->hasFocus()){
      //Without the keyboard focus, the cursor is an empty frame.
      painter.setPen(options.foreground);
      painter.drawRect(left, top, cellWidth - 1, cellHeight - 1);
    }else if(engine->cursorShape() == VTermEngine::UnderlineCursor){
      painter.fillRect(left, top + cellHeight - 2, cellWidth, 2, options.foreground);
    }else{
      painter.fillRect(left, top, 2, cellHeight, options.foreground);
    }
  }
}

void TerminalWidget::findIdentityColors(int columns){
  rowIdentity.fill(0, columns);
  if(!options.identityColors){ return; }
  //The widget gives a color to each line that starts with a prompt "user@host ... #".
  //This includes old lines in the scrollback. They show which user ran the commands above.
  //Build the text of the line and record the column of each character.
  QString text;
  QVector<int> columnOfCharacter;
  int lastColumn = qMin(columns, 300);
  for(int column = 0; column < lastColumn; column++){
    const TerminalCell &cell = rowCells[column];
    if(cell.width == 0){ continue; }
    QString cellText = cell.text.isEmpty() ? QString(" ") : cell.text;
    text.append(cellText);
    for(int count = 0; count < cellText.length(); count++){ columnOfCharacter << column; }
  }
  PromptMatch match = SessionInfo::matchPrompt(text);
  if(!match.valid){ return; }

  if(match.root){
    QRgb rootRgb = options.rootColor.rgb();
    for(int position = match.userStart; position < match.userStart + match.user.length(); position++){
      rowIdentity[columnOfCharacter[position]] = rootRgb;
    }
    rowIdentity[columnOfCharacter[match.markPosition]] = rootRgb;
  }
  //The git branch gets a color that the widget calculates from its name, in the same way as for a host name.
  if(options.gitBranchInPrompt && !match.branch.isEmpty()){
    QRgb branchRgb = hostColor(match.branch).rgb();
    for(int position = match.branchStart; position < match.branchStart + match.branch.length(); position++){
      rowIdentity[columnOfCharacter[position]] = branchRgb;
    }
  }
  //Only the names of other machines get a color.
  if(!SessionInfo::sameHost(match.host, session->localHostName())){
    QRgb hostRgb = hostColor(match.host).rgb();
    for(int position = match.hostStart; position < match.hostStart + match.host.length(); position++){
      rowIdentity[columnOfCharacter[position]] = hostRgb;
    }
  }
}

QColor TerminalWidget::hostColor(const QString &host) const{
  //The hue comes from the name. The saturation and the lightness are fixed so that the user
  //can read the color on the background. The color is bright on a dark theme and dark on a light theme.
  bool darkBackground = (options.background.lightness() < 128);
  return QColor::fromHsl(SessionInfo::hostHue(host), 200, darkBackground ? 160 : 90);
}

QString TerminalWidget::textBetween(const TextPosition &first, const TextPosition &last) const{
  qint64 dropped = engine->droppedLineCount();
  int columns = engine->columns();
  QString text;
  for(qint64 line = first.line; line <= last.line; line++){
    qint64 engineLine = line - dropped;
    if(engineLine < 0 || engineLine >= engine->lineCount()){ continue; }
    int firstColumn = (line == first.line) ? first.column : 0;
    int lastColumn = (line == last.line) ? last.column - 1 : columns - 1;
    //When the terminal breaks a long line at its right edge, the line continues in the
    //next row. No line break belongs there, and the spaces at the edge stay in the text.
    //Each other line ends with a real line break and loses the spaces at its end.
    bool continues = (line < last.line && engine->lineIsContinuation(engineLine + 1));
    if(lastColumn >= firstColumn){
      if(continues){ text.append(engine->lineTextWithSpaces(engineLine, firstColumn, lastColumn)); }
      else{ text.append(engine->lineText(engineLine, firstColumn, lastColumn)); }
    }
    if(!continues && line < last.line){ text.append('\n'); }
  }
  return text;
}

void TerminalWidget::selectMatch(int engineLine, int firstColumn, int lastColumn){
  qint64 stableLine = engineLine + engine->droppedLineCount();
  selectionAnchor.line = stableLine;
  selectionAnchor.column = firstColumn;
  selectionEnd.line = stableLine;
  selectionEnd.column = lastColumn;
  selectionActive = true;
  selecting = false;
  //Scroll so that the line is on the screen. If the view must move, put the line near the middle.
  int row = engineLine - firstVisibleLine();
  if(row < 0 || row >= engine->rows()){
    int wantedFirstLine = engineLine - engine->rows() / 2;
    scrollOffset = qBound(0, engine->scrollbackCount() - wantedFirstLine, engine->scrollbackCount());
    updateScrollBar();
  }
  this->update();
}

void TerminalWidget::updateBlinkTimer(){
  if(options.cursorBlink && this->hasFocus()){
    if(!blinkTimer->isActive()){ blinkTimer->start(); }
  }else{
    blinkTimer->stop();
    cursorBlinkOn = true;
  }
}

TerminalWidget::TextPosition TerminalWidget::cursorPosition() const{
  TextPosition position;
  position.line = engine->scrollbackCount() + engine->cursorRow() + engine->droppedLineCount();
  position.column = engine->cursorColumn();
  return position;
}

int TerminalWidget::firstVisibleLine() const{
  return engine->scrollbackCount() - scrollOffset;
}

TerminalWidget::TextPosition TerminalWidget::positionAt(const QPoint &point) const{
  TextPosition position;
  position.line = firstVisibleLine() + rowAt(point) + engine->droppedLineCount();
  position.column = columnAt(point);
  return position;
}

int TerminalWidget::rowAt(const QPoint &point) const{
  return qBound(0, (point.y() - margin) / cellHeight, engine->rows() - 1);
}

int TerminalWidget::columnAt(const QPoint &point) const{
  return qBound(0, (point.x() - margin) / cellWidth, engine->columns() - 1);
}

void TerminalWidget::selectionRange(TextPosition &first, TextPosition &last) const{
  bool anchorFirst = (selectionAnchor.line < selectionEnd.line)
      || (selectionAnchor.line == selectionEnd.line && selectionAnchor.column <= selectionEnd.column);
  first = anchorFirst ? selectionAnchor : selectionEnd;
  last = anchorFirst ? selectionEnd : selectionAnchor;
}

bool TerminalWidget::isSelected(qint64 line, int column) const{
  if(!selectionActive){ return false; }
  TextPosition first;
  TextPosition last;
  selectionRange(first, last);
  if(line < first.line || line > last.line){ return false; }
  if(line == first.line && column < first.column){ return false; }
  if(line == last.line && column > last.column){ return false; }
  return true;
}

void TerminalWidget::clearSelection(){
  if(!selectionActive){ return; }
  selectionActive = false;
  this->update();
}

void TerminalWidget::selectWordAt(const TextPosition &position){
  int engineLine = position.line - engine->droppedLineCount();
  //A cell belongs to a word when it contains a character that is not a separator.
  auto inWord = [this, engineLine](int column){
    TerminalCell cell = engine->cell(engineLine, column);
    if(cell.width == 0){ return true; } //This cell is the second half of a wide character.
    if(cell.text.isEmpty()){ return false; }
    return !wordSeparators.contains(cell.text.at(0));
  };
  selecting = false;
  if(!inWord(position.column)){ clearSelection(); return; }
  int firstColumn = position.column;
  int lastColumn = position.column;
  while(firstColumn > 0 && inWord(firstColumn - 1)){ firstColumn--; }
  while(lastColumn < engine->columns() - 1 && inWord(lastColumn + 1)){ lastColumn++; }
  selectionAnchor.line = position.line;
  selectionAnchor.column = firstColumn;
  selectionEnd.line = position.line;
  selectionEnd.column = lastColumn;
  selectionActive = true;
  this->update();
}

void TerminalWidget::selectLineAt(const TextPosition &position){
  selecting = false;
  selectionAnchor.line = position.line;
  selectionAnchor.column = 0;
  selectionEnd.line = position.line;
  selectionEnd.column = engine->columns() - 1;
  selectionActive = true;
  this->update();
  copySelectionToMouseClipboard();
}

void TerminalWidget::copySelectionToMouseClipboard(){
  if(!selectionActive){ return; }
  QClipboard *clipboard = QApplication::clipboard();
  if(clipboard->supportsSelection()){ clipboard->setText(selectedText(), QClipboard::Selection); }
}

bool TerminalWidget::mouseGoesToProgram(Qt::KeyboardModifiers modifiers) const{
  //Shift always gives the mouse back to the terminal so that the user can select text.
  if(modifiers & Qt::ShiftModifier){ return false; }
  return (engine->mouseMode() != VTermEngine::MouseNone && scrollOffset == 0);
}

int TerminalWidget::mouseButtonNumber(Qt::MouseButton button){
  if(button == Qt::MiddleButton){ return 2; }
  if(button == Qt::RightButton){ return 3; }
  return 1;
}

void TerminalWidget::pasteFrom(QClipboard::Mode mode){
  QClipboard *clipboard = QApplication::clipboard();
  if(mode == QClipboard::Selection && !clipboard->supportsSelection()){ mode = QClipboard::Clipboard; }
  QString text = clipboard->text(mode);
  if(text.isEmpty()){ return; }
  //A terminal sends the Enter key as a carriage return.
  text.replace("\r\n", "\r");
  text.replace('\n', '\r');
  //The emulator adds the paste markers when the program requested them.
  engine->startPaste();
  pty->write(text.toUtf8());
  engine->endPaste();
  scrollToBottom();
}

QByteArray TerminalWidget::bytesForKey(QKeyEvent *event) const{
  int key = event->key();
  Qt::KeyboardModifiers modifiers = event->modifiers();
  QByteArray bytes = event->text().toUtf8();
  if(bytes.isEmpty() && (modifiers & Qt::ControlModifier)){
    //The user pressed Ctrl with a key that gave no text. Build the control character.
    if(key >= Qt::Key_At && key <= Qt::Key_Underscore){ bytes = QByteArray(1, static_cast<char>(key - Qt::Key_At)); }
    else if(key == Qt::Key_Space){ bytes = QByteArray(1, '\0'); }
  }
  if(bytes.isEmpty()){ return bytes; }
  //The terminal sends Alt as an escape character before the key.
  if(modifiers & Qt::AltModifier){ bytes.prepend('\x1b'); }
  return bytes;
}
