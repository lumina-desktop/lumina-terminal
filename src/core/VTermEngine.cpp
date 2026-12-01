//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "VTermEngine.h"

#include <QVector>

#include <deque>
#include <string.h>

#include <vterm.h>

//One stored scrollback line. The engine does not store the blank cells at the end of the line.
typedef QVector<VTermScreenCell> ScrollbackLine;

struct VTermEngine::Private{
  VTermEngine *owner;
  VTerm *emulator;
  VTermScreen *screen;
  VTermState *state;

  std::deque<ScrollbackLine> scrollback; //The front is the oldest line.
  //For each scrollback line: true when the line after it is its wrapped rest.
  //(The name "continuation" comes from the libvterm field that gives the value.)
  std::deque<bool> scrollbackContinuation;
  int scrollbackLimit;
  qint64 droppedLines;

  //The state that the program set.
  int cursorRow;
  int cursorColumn;
  bool cursorVisible;
  VTermEngine::CursorShape cursorShape;
  bool alternateScreen;
  VTermEngine::MouseMode mouseMode;
  QString title;
  QByteArray titleBuffer;
  QByteArray oscBuffer;

  //The changes that the engine collects while libvterm is in operation. The engine reports them one time after that.
  int damageFirstRow; //-1: no row has damage.
  int damageLastRow;
  int pushedLines;
  bool scrollbackTouched;
  bool cursorChanged;

  void addDamage(int firstRow, int lastRow);
  void trimScrollback();
  void reportChanges();

  //The callbacks of libvterm. "user" is this structure.
  static void onOutput(const char *bytes, size_t length, void *user);
  static int onDamage(VTermRect rect, void *user);
  static int onMoveCursor(VTermPos position, VTermPos oldPosition, int visible, void *user);
  static int onSetTermProp(VTermProp property, VTermValue *value, void *user);
  static int onBell(void *user);
  static int onScrollbackPush(int columns, const VTermScreenCell *cells, void *user);
  static int onScrollbackPop(int columns, VTermScreenCell *cells, void *user);
  static int onScrollbackClear(void *user);
  static int onUnknownOsc(int command, VTermStringFragment fragment, void *user);
};

//The callback tables must stay valid while the emulator exists.
static VTermScreenCallbacks screenCallbacks;
static VTermStateFallbacks fallbackCallbacks;
static bool screenCallbacksReady = false;

static VTermModifier convertModifiers(Qt::KeyboardModifiers modifiers){
  int result = VTERM_MOD_NONE;
  if(modifiers & Qt::ShiftModifier){ result |= VTERM_MOD_SHIFT; }
  if(modifiers & Qt::AltModifier){ result |= VTERM_MOD_ALT; }
  if(modifiers & Qt::ControlModifier){ result |= VTERM_MOD_CTRL; }
  return static_cast<VTermModifier>(result);
}

static TerminalCell convertCell(const VTermScreen *screen, const VTermScreenCell &source){
  TerminalCell cell;
  if(source.chars[0] == static_cast<uint32_t>(-1)){
    //This cell is the second half of a wide character.
    cell.width = 0;
  }else{
    cell.width = (source.width > 1) ? 2 : 1;
    int length = 0;
    while(length < VTERM_MAX_CHARS_PER_CELL && source.chars[length] != 0){ length++; }
    if(length > 0){ cell.text = QString::fromUcs4(reinterpret_cast<const char32_t*>(source.chars), length); }
  }
  cell.bold = source.attrs.bold;
  cell.italic = source.attrs.italic;
  cell.underline = (source.attrs.underline != VTERM_UNDERLINE_OFF);
  cell.strike = source.attrs.strike;
  cell.reverse = source.attrs.reverse;
  cell.conceal = source.attrs.conceal;

  cell.defaultForeground = VTERM_COLOR_IS_DEFAULT_FG(&source.fg);
  if(!cell.defaultForeground){
    VTermColor color = source.fg;
    vterm_screen_convert_color_to_rgb(screen, &color);
    cell.foreground = qRgb(color.rgb.red, color.rgb.green, color.rgb.blue);
  }
  cell.defaultBackground = VTERM_COLOR_IS_DEFAULT_BG(&source.bg);
  if(!cell.defaultBackground){
    VTermColor color = source.bg;
    vterm_screen_convert_color_to_rgb(screen, &color);
    cell.background = qRgb(color.rgb.red, color.rgb.green, color.rgb.blue);
  }
  return cell;
}

// === PRIVATE STRUCTURE ===
void VTermEngine::Private::addDamage(int firstRow, int lastRow){
  if(damageFirstRow < 0){
    damageFirstRow = firstRow;
    damageLastRow = lastRow;
  }else{
    damageFirstRow = qMin(damageFirstRow, firstRow);
    damageLastRow = qMax(damageLastRow, lastRow);
  }
}

void VTermEngine::Private::trimScrollback(){
  int limit = qMax(0, scrollbackLimit);
  while(static_cast<int>(scrollback.size()) > limit){
    scrollback.pop_front();
    scrollbackContinuation.pop_front();
    droppedLines++;
    scrollbackTouched = true;
  }
}

void VTermEngine::Private::reportChanges(){
  int rowCount = owner->rows();
  bool scrolled = scrollbackTouched;
  int pushed = pushedLines;
  int firstRow = damageFirstRow;
  int lastRow = damageLastRow;
  bool cursor = cursorChanged;
  scrollbackTouched = false;
  pushedLines = 0;
  damageFirstRow = -1;
  damageLastRow = -1;
  cursorChanged = false;

  if(scrolled){
    //Each row shows different content now.
    firstRow = 0;
    lastRow = rowCount - 1;
    emit owner->scrollbackChanged(pushed);
  }
  if(firstRow >= 0){
    emit owner->rowsDamaged(qMax(0, firstRow), qMin(rowCount - 1, lastRow), scrolled);
  }
  if(cursor){ emit owner->cursorMoved(); }
}

void VTermEngine::Private::onOutput(const char *bytes, size_t length, void *user){
  Private *self = static_cast<Private*>(user);
  emit self->owner->bytesForProgram(QByteArray(bytes, length));
}

int VTermEngine::Private::onDamage(VTermRect rect, void *user){
  Private *self = static_cast<Private*>(user);
  self->addDamage(rect.start_row, rect.end_row - 1);
  return 1;
}

int VTermEngine::Private::onMoveCursor(VTermPos position, VTermPos, int, void *user){
  Private *self = static_cast<Private*>(user);
  self->cursorRow = position.row;
  self->cursorColumn = position.col;
  self->cursorChanged = true;
  return 1;
}

int VTermEngine::Private::onSetTermProp(VTermProp property, VTermValue *value, void *user){
  Private *self = static_cast<Private*>(user);
  switch(property){
    case VTERM_PROP_CURSORVISIBLE:
      self->cursorVisible = value->boolean;
      self->cursorChanged = true;
      break;
    case VTERM_PROP_CURSORSHAPE:
      if(value->number == VTERM_PROP_CURSORSHAPE_UNDERLINE){ self->cursorShape = VTermEngine::UnderlineCursor; }
      else if(value->number == VTERM_PROP_CURSORSHAPE_BAR_LEFT){ self->cursorShape = VTermEngine::BarCursor; }
      else{ self->cursorShape = VTermEngine::BlockCursor; }
      self->cursorChanged = true;
      break;
    case VTERM_PROP_ALTSCREEN:
      self->alternateScreen = value->boolean;
      self->addDamage(0, self->owner->rows() - 1);
      break;
    case VTERM_PROP_MOUSE:
      if(value->number == VTERM_PROP_MOUSE_CLICK){ self->mouseMode = VTermEngine::MouseClick; }
      else if(value->number == VTERM_PROP_MOUSE_DRAG){ self->mouseMode = VTermEngine::MouseDrag; }
      else if(value->number == VTERM_PROP_MOUSE_MOVE){ self->mouseMode = VTermEngine::MouseMove; }
      else{ self->mouseMode = VTermEngine::MouseNone; }
      break;
    case VTERM_PROP_TITLE:
      //The title can arrive in more than one piece.
      if(value->string.initial){ self->titleBuffer.clear(); }
      self->titleBuffer.append(value->string.str, value->string.len);
      if(value->string.final){
        self->title = QString::fromUtf8(self->titleBuffer);
        emit self->owner->titleChanged(self->title);
      }
      break;
    default:
      break;
  }
  return 1;
}

int VTermEngine::Private::onBell(void *user){
  Private *self = static_cast<Private*>(user);
  emit self->owner->bell();
  return 1;
}

int VTermEngine::Private::onScrollbackPush(int columns, const VTermScreenCell *cells, void *user){
  Private *self = static_cast<Private*>(user);
  //Do not store the blank cells at the end of the line.
  int used = columns;
  while(used > 0){
    const VTermScreenCell &last = cells[used - 1];
    bool blank = (last.chars[0] == 0 && VTERM_COLOR_IS_DEFAULT_BG(&last.bg) && !last.attrs.reverse);
    if(!blank){ break; }
    used--;
  }
  ScrollbackLine line(used);
  for(int column = 0; column < used; column++){ line[column] = cells[column]; }
  self->scrollback.push_back(line);
  //Before libvterm gives the line to this function, it moves its line information up by one row.
  //Row 0 then describes the line that comes after the line that goes out of the screen.
  //As a result, the flag of row 0 tells if the line after the pushed line continues it.
  const VTermLineInfo *information = vterm_state_get_lineinfo(self->state, 0);
  self->scrollbackContinuation.push_back(information != nullptr && information->continuation);
  self->pushedLines++;
  self->scrollbackTouched = true;
  self->trimScrollback();
  return 1;
}

int VTermEngine::Private::onScrollbackPop(int columns, VTermScreenCell *cells, void *user){
  Private *self = static_cast<Private*>(user);
  if(self->scrollback.empty()){ return 0; }
  const ScrollbackLine &line = self->scrollback.back();
  VTermScreenCell blank;
  memset(&blank, 0, sizeof(blank));
  blank.width = 1;
  vterm_state_get_default_colors(self->state, &blank.fg, &blank.bg);
  for(int column = 0; column < columns; column++){
    cells[column] = (column < line.size()) ? line[column] : blank;
  }
  self->scrollback.pop_back();
  self->scrollbackContinuation.pop_back();
  self->scrollbackTouched = true;
  return 1;
}

int VTermEngine::Private::onScrollbackClear(void *user){
  Private *self = static_cast<Private*>(user);
  self->droppedLines += self->scrollback.size();
  self->scrollback.clear();
  self->scrollbackContinuation.clear();
  self->scrollbackTouched = true;
  return 1;
}

int VTermEngine::Private::onUnknownOsc(int command, VTermStringFragment fragment, void *user){
  Private *self = static_cast<Private*>(user);
  //The text can arrive in more than one piece.
  if(fragment.initial){ self->oscBuffer.clear(); }
  if(self->oscBuffer.size() + static_cast<int>(fragment.len) <= 8192){ //The engine cuts off a text that is longer.
    self->oscBuffer.append(fragment.str, fragment.len);
  }
  if(fragment.final){
    QByteArray payload = self->oscBuffer;
    self->oscBuffer.clear();
    emit self->owner->oscReceived(command, payload);
  }
  return 1;
}

// === PUBLIC ===
VTermEngine::VTermEngine(int rows, int columns, int scrollbackLimit, QObject *parent) : QObject(parent){
  d = new Private;
  d->owner = this;
  d->scrollbackLimit = scrollbackLimit;
  d->droppedLines = 0;
  d->cursorRow = 0;
  d->cursorColumn = 0;
  d->cursorVisible = true;
  d->cursorShape = BlockCursor;
  d->alternateScreen = false;
  d->mouseMode = MouseNone;
  d->damageFirstRow = -1;
  d->damageLastRow = -1;
  d->pushedLines = 0;
  d->scrollbackTouched = false;
  d->cursorChanged = false;

  if(!screenCallbacksReady){
    memset(&screenCallbacks, 0, sizeof(screenCallbacks));
    screenCallbacks.damage = &Private::onDamage;
    screenCallbacks.movecursor = &Private::onMoveCursor;
    screenCallbacks.settermprop = &Private::onSetTermProp;
    screenCallbacks.bell = &Private::onBell;
    screenCallbacks.sb_pushline = &Private::onScrollbackPush;
    screenCallbacks.sb_popline = &Private::onScrollbackPop;
    screenCallbacks.sb_clear = &Private::onScrollbackClear;
    memset(&fallbackCallbacks, 0, sizeof(fallbackCallbacks));
    fallbackCallbacks.osc = &Private::onUnknownOsc;
    screenCallbacksReady = true;
  }

  d->emulator = vterm_new(qMax(1, rows), qMax(1, columns));
  vterm_set_utf8(d->emulator, 1);
  vterm_output_set_callback(d->emulator, &Private::onOutput, d);
  d->state = vterm_obtain_state(d->emulator);
  d->screen = vterm_obtain_screen(d->emulator);
  vterm_screen_set_callbacks(d->screen, &screenCallbacks, d);
  vterm_screen_set_unrecognised_fallbacks(d->screen, &fallbackCallbacks, d);
  vterm_screen_enable_altscreen(d->screen, 1);
  vterm_screen_enable_reflow(d->screen, true);
  //libvterm reports damage for each row. The engine sets no "moverect" callback.
  //As a result, libvterm reports a scrolled area as damage and the widget paints those rows again.
  vterm_screen_set_damage_merge(d->screen, VTERM_DAMAGE_ROW);
  vterm_screen_reset(d->screen, 1);
  //No object listens at this time. Discard the changes that the reset reported.
  d->damageFirstRow = -1;
  d->damageLastRow = -1;
  d->cursorChanged = false;
}

VTermEngine::~VTermEngine(){
  vterm_free(d->emulator);
  delete d;
}

int VTermEngine::rows() const{
  int rowCount = 0;
  int columnCount = 0;
  vterm_get_size(d->emulator, &rowCount, &columnCount);
  return rowCount;
}

int VTermEngine::columns() const{
  int rowCount = 0;
  int columnCount = 0;
  vterm_get_size(d->emulator, &rowCount, &columnCount);
  return columnCount;
}

void VTermEngine::resize(int rows, int columns){
  rows = qMax(1, rows);
  columns = qMax(1, columns);
  if(rows == this->rows() && columns == this->columns()){ return; }
  vterm_set_size(d->emulator, rows, columns);
  vterm_screen_flush_damage(d->screen);
  d->addDamage(0, rows - 1);
  d->reportChanges();
}

int VTermEngine::scrollbackCount() const{
  return static_cast<int>(d->scrollback.size());
}

int VTermEngine::lineCount() const{
  return scrollbackCount() + rows();
}

qint64 VTermEngine::droppedLineCount() const{
  return d->droppedLines;
}

void VTermEngine::setScrollbackLimit(int lines){
  d->scrollbackLimit = qMax(0, lines);
  d->trimScrollback();
  d->reportChanges();
}

void VTermEngine::clearScrollback(){
  Private::onScrollbackClear(d);
  d->reportChanges();
}

void VTermEngine::reset(){
  vterm_screen_reset(d->screen, 1);
  vterm_screen_flush_damage(d->screen);
  d->addDamage(0, rows() - 1);
  d->reportChanges();
}

void VTermEngine::setPaletteColor(int index, QRgb color){
  if(index < 0 || index > 15){ return; }
  VTermColor converted;
  vterm_color_rgb(&converted, qRed(color), qGreen(color), qBlue(color));
  vterm_state_set_palette_color(d->state, index, &converted);
  //The cells store the color number. As a result, the text that is on the screen also changes.
  d->addDamage(0, rows() - 1);
  d->reportChanges();
}

TerminalCell VTermEngine::cell(int line, int column) const{
  int scrollbackLines = scrollbackCount();
  if(line < 0 || column < 0 || column >= columns()){ return TerminalCell(); }
  if(line < scrollbackLines){
    const ScrollbackLine &stored = d->scrollback[line];
    if(column >= stored.size()){ return TerminalCell(); }
    return convertCell(d->screen, stored[column]);
  }
  VTermPos position;
  position.row = line - scrollbackLines;
  position.col = column;
  VTermScreenCell source;
  if(position.row >= rows() || vterm_screen_get_cell(d->screen, position, &source) == 0){ return TerminalCell(); }
  return convertCell(d->screen, source);
}

QString VTermEngine::lineText(int line, int firstColumn, int lastColumn) const{
  QString text = lineTextWithSpaces(line, firstColumn, lastColumn);
  while(text.endsWith(' ')){ text.chop(1); }
  return text;
}

QString VTermEngine::lineTextWithSpaces(int line, int firstColumn, int lastColumn) const{
  QString text;
  firstColumn = qMax(0, firstColumn);
  lastColumn = qMin(columns() - 1, lastColumn);
  for(int column = firstColumn; column <= lastColumn; column++){
    TerminalCell current = cell(line, column);
    if(current.width == 0){ continue; }
    text.append(current.text.isEmpty() ? QString(" ") : current.text);
  }
  return text;
}

bool VTermEngine::lineIsContinuation(int line) const{
  int scrollbackLines = scrollbackCount();
  if(line < 0){ return false; }
  //In the scrollback, the engine stores the flag with the line before (see onScrollbackPush).
  if(line < scrollbackLines){ return (line > 0) ? d->scrollbackContinuation[line - 1] : false; }
  int row = line - scrollbackLines;
  if(row >= rows()){ return false; }
  const VTermLineInfo *information = vterm_state_get_lineinfo(d->state, row);
  return (information != nullptr && information->continuation);
}

QString VTermEngine::lineText(int line) const{
  return lineText(line, 0, columns() - 1);
}

QString VTermEngine::lineText(int line, QVector<int> &columnOfCharacter) const{
  QString text;
  columnOfCharacter.clear();
  int columnCount = columns();
  for(int column = 0; column < columnCount; column++){
    TerminalCell current = cell(line, column);
    if(current.width == 0){ continue; }
    QString cellText = current.text.isEmpty() ? QString(" ") : current.text;
    text.append(cellText);
    for(int count = 0; count < cellText.length(); count++){ columnOfCharacter << column; }
  }
  while(text.endsWith(' ')){
    text.chop(1);
    columnOfCharacter.removeLast();
  }
  return text;
}

int VTermEngine::cursorRow() const{ return d->cursorRow; }
int VTermEngine::cursorColumn() const{ return d->cursorColumn; }
bool VTermEngine::cursorVisible() const{ return d->cursorVisible; }
VTermEngine::CursorShape VTermEngine::cursorShape() const{ return d->cursorShape; }
bool VTermEngine::alternateScreen() const{ return d->alternateScreen; }
VTermEngine::MouseMode VTermEngine::mouseMode() const{ return d->mouseMode; }
QString VTermEngine::title() const{ return d->title; }

void VTermEngine::processOutput(const QByteArray &bytes){
  vterm_input_write(d->emulator, bytes.constData(), bytes.size());
  vterm_screen_flush_damage(d->screen);
  d->reportChanges();
}

bool VTermEngine::sendKey(int key, Qt::KeyboardModifiers modifiers){
  VTermKey code = VTERM_KEY_NONE;
  switch(key){
    case Qt::Key_Return:
    case Qt::Key_Enter: code = VTERM_KEY_ENTER; break;
    case Qt::Key_Tab: code = VTERM_KEY_TAB; break;
    case Qt::Key_Backtab: code = VTERM_KEY_TAB; modifiers |= Qt::ShiftModifier; break;
    case Qt::Key_Backspace: code = VTERM_KEY_BACKSPACE; break;
    case Qt::Key_Escape: code = VTERM_KEY_ESCAPE; break;
    case Qt::Key_Up: code = VTERM_KEY_UP; break;
    case Qt::Key_Down: code = VTERM_KEY_DOWN; break;
    case Qt::Key_Left: code = VTERM_KEY_LEFT; break;
    case Qt::Key_Right: code = VTERM_KEY_RIGHT; break;
    case Qt::Key_Insert: code = VTERM_KEY_INS; break;
    case Qt::Key_Delete: code = VTERM_KEY_DEL; break;
    case Qt::Key_Home: code = VTERM_KEY_HOME; break;
    case Qt::Key_End: code = VTERM_KEY_END; break;
    case Qt::Key_PageUp: code = VTERM_KEY_PAGEUP; break;
    case Qt::Key_PageDown: code = VTERM_KEY_PAGEDOWN; break;
    default: break;
  }
  if(key >= Qt::Key_F1 && key <= Qt::Key_F35){
    code = static_cast<VTermKey>(VTERM_KEY_FUNCTION(key - Qt::Key_F1 + 1));
  }
  if(code == VTERM_KEY_NONE){ return false; }

  if(code == VTERM_KEY_BACKSPACE && (modifiers & Qt::ControlModifier)){
    //This is the traditional code of Ctrl+Backspace.
    emit bytesForProgram(QByteArray("\x08"));
    return true;
  }
  if(code == VTERM_KEY_ENTER || code == VTERM_KEY_BACKSPACE || code == VTERM_KEY_ESCAPE){
    //With Shift or Ctrl, libvterm sends a newer key encoding that most shells print as text.
    //Send the plain key and not that encoding. Alt stays.
    modifiers &= ~(Qt::ShiftModifier | Qt::ControlModifier);
  }
  vterm_keyboard_key(d->emulator, code, convertModifiers(modifiers));
  return true;
}

void VTermEngine::startPaste(){
  vterm_keyboard_start_paste(d->emulator);
}

void VTermEngine::endPaste(){
  vterm_keyboard_end_paste(d->emulator);
}

void VTermEngine::sendMouseMove(int row, int column, Qt::KeyboardModifiers modifiers){
  vterm_mouse_move(d->emulator, row, column, convertModifiers(modifiers));
}

void VTermEngine::sendMouseButton(int button, bool pressed, Qt::KeyboardModifiers modifiers){
  vterm_mouse_button(d->emulator, button, pressed, convertModifiers(modifiers));
}

void VTermEngine::setFocus(bool focused){
  if(focused){ vterm_state_focus_in(d->state); }
  else{ vterm_state_focus_out(d->state); }
}
