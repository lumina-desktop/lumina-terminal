//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "ConfigDialog.h"

#include <QApplication>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QIcon>
#include <QPixmap>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLocale>
#include <QVBoxLayout>

#include "HistorySearch.h"
#include "TerminalOptions.h"

//The position of the root color in the color arrays. The positions 0 to 15 are the terminal colors.
static const int rootColorIndex = 16;

ConfigDialog::ConfigDialog(Settings *programSettings, QWidget *parent) : QDialog(parent){
  settings = programSettings;
  this->setWindowTitle(tr("Terminal Settings"));

  pages = new QTabWidget(this);
  pages->addTab(createGeneralPage(), tr("General"));
  pages->addTab(createColorsPage(), tr("Colors"));
  pages->addTab(createSshPage(), tr("SSH"));
  pages->addTab(createHistoryPage(), tr("History"));

  QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Apply | QDialogButtonBox::Cancel, this);
  connect(buttons, &QDialogButtonBox::accepted, this, &ConfigDialog::acceptAndApply);
  connect(buttons, &QDialogButtonBox::rejected, this, &ConfigDialog::reject);
  connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, &ConfigDialog::apply);

  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->addWidget(pages);
  layout->addWidget(buttons);

  load();
}

void ConfigDialog::showPage(Page page){
  pages->setCurrentIndex(static_cast<int>(page));
}

void ConfigDialog::addSshTarget(const QString &target){
  QString text = target.simplified();
  //The word "ssh" at the start is not a part of the target.
  if(text.startsWith("ssh ")){ text = text.mid(4).trimmed(); }
  if(text.isEmpty() || sshTargets().contains(text)){ return; }
  QListWidgetItem *item = new QListWidgetItem(text, sshList);
  item->setFlags(item->flags() | Qt::ItemIsEditable);
}

QStringList ConfigDialog::sshTargets() const{
  QStringList targets;
  for(int row = 0; row < sshList->count(); row++){
    QString text = sshList->item(row)->text().simplified();
    if(!text.isEmpty()){ targets << text; }
  }
  return targets;
}

// === PUBLIC SLOTS ===
void ConfigDialog::apply(){
  if(systemFontBox->isChecked()){
    settings->setFontFamily(QString());
    settings->setFontSize(0);
  }else{
    settings->setFontFamily(fontFamilyBox->currentFont().family());
    settings->setFontSize(fontSizeBox->value());
  }
  settings->setScrollbackLines(scrollbackBox->value());
  settings->setOpacityEnabled(opacityBox->isChecked());
  settings->setOpacity(opacitySlider->value() / 100.0);
  settings->setIdentityColors(identityBox->isChecked());
  settings->setShowGitBranch(gitBranchBox->isChecked());
  settings->setGitBranchInPrompt(gitPromptBox->isChecked());
  settings->setCursorBlink(cursorBlinkBox->isChecked());
  settings->setShellIntegration(integrationBox->isChecked());
  settings->setShowClock(clockBox->isChecked());
  settings->setClockFormat(clockFormatEdit->text().isEmpty() ? QString("HH:mm") : clockFormatEdit->text());
  settings->setConfirmClose(confirmCloseBox->isChecked());
  settings->setRestoreSession(restoreSessionBox->isChecked());

  for(int index = 0; index < 16; index++){ settings->setPaletteColor(index, chosenColors[index]); }
  settings->setRootColor(chosenColors[rootColorIndex]);

  //If the user typed a target but did not add it to the list, add it now.
  addTypedSshTarget();
  settings->setSshTargets(sshTargets());

  //The dialog saves the default directory as "not set".
  //As a result, the default directory always agrees with the home directory.
  QString historyDirectory = historyDirectoryEdit->text().trimmed();
  if(historyDirectory == QDir::homePath() + "/.lterm"){ historyDirectory.clear(); }
  settings->setHistoryDirectory(historyDirectory);
  settings->setHistoryEnabled(historyBox->isChecked());
}

// === PRIVATE SLOTS ===
void ConfigDialog::acceptAndApply(){
  apply();
  this->accept();
}

void ConfigDialog::updateEnabledParts(){
  fontFamilyBox->setEnabled(!systemFontBox->isChecked());
  fontSizeBox->setEnabled(!systemFontBox->isChecked());
  opacitySlider->setEnabled(opacityBox->isChecked());
  opacityLabel->setText(QString("%1 %").arg(opacitySlider->value()));
  clockFormatEdit->setEnabled(clockBox->isChecked());
}

void ConfigDialog::addTypedSshTarget(){
  addSshTarget(sshEdit->text());
  sshEdit->clear();
}

void ConfigDialog::removeSelectedSshTarget(){
  delete sshList->currentItem();
}

void ConfigDialog::chooseColor(){
  int index = sender()->property("colorIndex").toInt();
  QColor start = chosenColors[index];
  if(!start.isValid()){
    TerminalOptions defaults = TerminalOptions::defaults(QApplication::palette());
    start = (index == rootColorIndex) ? defaults.rootColor : defaults.palette[index];
  }
  QColor chosen = QColorDialog::getColor(start, this, tr("Choose Color"));
  if(!chosen.isValid()){ return; } //The user cancelled the color dialog.
  chosenColors[index] = chosen;
  showColor(index);
}

void ConfigDialog::resetColors(){
  for(int index = 0; index <= rootColorIndex; index++){
    chosenColors[index] = QColor();
    showColor(index);
  }
}

void ConfigDialog::chooseHistoryDirectory(){
  QString directory = QFileDialog::getExistingDirectory(this, tr("Directory for the History Files"), historyDirectoryEdit->text());
  if(!directory.isEmpty()){ historyDirectoryEdit->setText(directory); }
}

// === PRIVATE ===
QWidget* ConfigDialog::createGeneralPage(){
  QWidget *page = new QWidget(this);

  QGroupBox *fontGroup = new QGroupBox(tr("Font"), page);
  QFormLayout *fontLayout = new QFormLayout(fontGroup);
  systemFontBox = new QCheckBox(tr("Use the fixed-width font of the system"), fontGroup);
  fontFamilyBox = new QFontComboBox(fontGroup);
  fontFamilyBox->setFontFilters(QFontComboBox::MonospacedFonts);
  fontSizeBox = new QSpinBox(fontGroup);
  fontSizeBox->setRange(4, 200);
  fontLayout->addRow(systemFontBox);
  fontLayout->addRow(tr("Font:"), fontFamilyBox);
  fontLayout->addRow(tr("Size:"), fontSizeBox);

  QGroupBox *appearanceGroup = new QGroupBox(tr("Appearance"), page);
  QFormLayout *appearanceLayout = new QFormLayout(appearanceGroup);
  opacityBox = new QCheckBox(tr("See-through background"), appearanceGroup);
  opacitySlider = new QSlider(Qt::Horizontal, appearanceGroup);
  opacitySlider->setRange(10, 100);
  opacityLabel = new QLabel(appearanceGroup);
  QHBoxLayout *opacityRow = new QHBoxLayout();
  opacityRow->addWidget(opacitySlider);
  opacityRow->addWidget(opacityLabel);
  identityBox = new QCheckBox(tr("Mark root in red and color the names of remote hosts"), appearanceGroup);
  gitBranchBox = new QCheckBox(tr("Show the git branch of the current directory in the tab"), appearanceGroup);
  cursorBlinkBox = new QCheckBox(tr("Blinking cursor"), appearanceGroup);
  clockBox = new QCheckBox(tr("Show a clock at the top right of the window"), appearanceGroup);
  clockFormatEdit = new QLineEdit(appearanceGroup);
  clockFormatEdit->setToolTip(tr("HH: hour, mm: minute, ss: second, AP: AM or PM"));
  appearanceLayout->addRow(opacityBox);
  appearanceLayout->addRow(tr("Opacity:"), opacityRow);
  appearanceLayout->addRow(new QLabel(tr("A see-through background applies to windows opened after the change."), appearanceGroup));
  appearanceLayout->addRow(identityBox);
  appearanceLayout->addRow(gitBranchBox);
  gitPromptBox = new QCheckBox(tr("Show the git branch in the prompt, after the directory"), appearanceGroup);
  gitPromptBox->setToolTip(tr("For a bash shell on this machine with shell integration. Takes effect in terminals opened afterwards."));
  appearanceLayout->addRow(gitPromptBox);
  appearanceLayout->addRow(cursorBlinkBox);
  appearanceLayout->addRow(clockBox);
  appearanceLayout->addRow(tr("Clock format:"), clockFormatEdit);

  QGroupBox *behaviorGroup = new QGroupBox(tr("Behavior"), page);
  QFormLayout *behaviorLayout = new QFormLayout(behaviorGroup);
  scrollbackBox = new QSpinBox(behaviorGroup);
  scrollbackBox->setRange(0, 1000000);
  scrollbackBox->setSingleStep(500);
  scrollbackBox->setSuffix(tr(" lines"));
  integrationBox = new QCheckBox(tr("Load shell integration into bash and zsh (new terminals)"), behaviorGroup);
  confirmCloseBox = new QCheckBox(tr("Ask before closing while a program is running"), behaviorGroup);
  restoreSessionBox = new QCheckBox(tr("Open the windows, tabs and split views of the last time again at start"), behaviorGroup);
  behaviorLayout->addRow(tr("Scrollback:"), scrollbackBox);
  behaviorLayout->addRow(integrationBox);
  behaviorLayout->addRow(confirmCloseBox);
  behaviorLayout->addRow(restoreSessionBox);

  QVBoxLayout *layout = new QVBoxLayout(page);
  layout->addWidget(fontGroup);
  layout->addWidget(appearanceGroup);
  layout->addWidget(behaviorGroup);
  layout->addStretch(1);

  connect(systemFontBox, &QCheckBox::toggled, this, &ConfigDialog::updateEnabledParts);
  connect(opacityBox, &QCheckBox::toggled, this, &ConfigDialog::updateEnabledParts);
  connect(clockBox, &QCheckBox::toggled, this, &ConfigDialog::updateEnabledParts);
  connect(opacitySlider, &QSlider::valueChanged, this, &ConfigDialog::updateEnabledParts);
  return page;
}

QWidget* ConfigDialog::createColorsPage(){
  QWidget *page = new QWidget(this);
  QLabel *explanation = new QLabel(tr("The text and background colors follow the desktop theme. "
      "These are the 16 named colors that programs use (for example the colors of \"ls\"), "
      "and the color that marks root."), page);
  explanation->setWordWrap(true);

  static const char *colorNames[8] = { "Black", "Red", "Green", "Yellow", "Blue", "Magenta", "Cyan", "White" };
  QGridLayout *grid = new QGridLayout();
  grid->addWidget(new QLabel(tr("Normal"), page), 0, 1);
  grid->addWidget(new QLabel(tr("Bright"), page), 0, 2);
  for(int row = 0; row < 8; row++){
    grid->addWidget(new QLabel(tr(colorNames[row]), page), row + 1, 0);
    for(int bright = 0; bright < 2; bright++){
      int index = row + bright * 8;
      colorButtons[index] = new QPushButton(page);
      colorButtons[index]->setProperty("colorIndex", index);
      connect(colorButtons[index], &QPushButton::clicked, this, &ConfigDialog::chooseColor);
      grid->addWidget(colorButtons[index], row + 1, bright + 1);
    }
  }
  grid->addWidget(new QLabel(tr("Root marking"), page), 9, 0);
  colorButtons[rootColorIndex] = new QPushButton(page);
  colorButtons[rootColorIndex]->setProperty("colorIndex", rootColorIndex);
  connect(colorButtons[rootColorIndex], &QPushButton::clicked, this, &ConfigDialog::chooseColor);
  grid->addWidget(colorButtons[rootColorIndex], 9, 1);

  QPushButton *resetButton = new QPushButton(tr("Use the Built-in Colors"), page);
  connect(resetButton, &QPushButton::clicked, this, &ConfigDialog::resetColors);

  QVBoxLayout *layout = new QVBoxLayout(page);
  layout->addWidget(explanation);
  layout->addLayout(grid);
  layout->addWidget(resetButton, 0, Qt::AlignLeft);
  layout->addStretch(1);
  return page;
}

QWidget* ConfigDialog::createSshPage(){
  QWidget *page = new QWidget(this);
  QLabel *explanation = new QLabel(tr("Saved ssh targets appear in the right click menu of the terminal. "
      "Choosing one opens a new tab and connects. "
      "A target is what follows the word ssh, for example: admin@server   or   -p 2222 admin@server"), page);
  explanation->setWordWrap(true);

  sshList = new QListWidget(page);
  sshEdit = new QLineEdit(page);
  sshEdit->setPlaceholderText(tr("user@server"));
  QPushButton *addButton = new QPushButton(tr("Add"), page);
  QPushButton *removeButton = new QPushButton(tr("Remove"), page);
  QHBoxLayout *editRow = new QHBoxLayout();
  editRow->addWidget(sshEdit, 1);
  editRow->addWidget(addButton);
  editRow->addWidget(removeButton);

  QVBoxLayout *layout = new QVBoxLayout(page);
  layout->addWidget(explanation);
  layout->addWidget(sshList, 1);
  layout->addLayout(editRow);

  connect(addButton, &QPushButton::clicked, this, &ConfigDialog::addTypedSshTarget);
  connect(sshEdit, &QLineEdit::returnPressed, this, &ConfigDialog::addTypedSshTarget);
  connect(removeButton, &QPushButton::clicked, this, &ConfigDialog::removeSelectedSshTarget);
  return page;
}

QWidget* ConfigDialog::createHistoryPage(){
  QWidget *page = new QWidget(this);
  historyBox = new QCheckBox(tr("Save everything the terminals show, and the commands, in files"), page);
  QLabel *explanation = new QLabel(tr("For every terminal two files are written: one with all the text the terminal showed "
      "and one with the commands that were entered. The file names hold the time, the host, and the window, tab and pane number. "
      "Text that is typed without being shown, such as a password, is not saved. "
      "The files are never deleted by the terminal."), page);
  explanation->setWordWrap(true);

  historyDirectoryEdit = new QLineEdit(page);
  QPushButton *browseButton = new QPushButton(tr("Choose..."), page);
  QHBoxLayout *directoryRow = new QHBoxLayout();
  directoryRow->addWidget(new QLabel(tr("Directory:"), page));
  directoryRow->addWidget(historyDirectoryEdit, 1);
  directoryRow->addWidget(browseButton);
  historySizeLabel = new QLabel(page);

  QVBoxLayout *layout = new QVBoxLayout(page);
  layout->addWidget(historyBox);
  layout->addWidget(explanation);
  layout->addLayout(directoryRow);
  layout->addWidget(historySizeLabel);
  layout->addStretch(1);

  connect(browseButton, &QPushButton::clicked, this, &ConfigDialog::chooseHistoryDirectory);
  return page;
}

void ConfigDialog::load(){
  QFont systemFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
  bool useSystemFont = (settings->fontFamily().isEmpty() && settings->fontSize() == 0);
  systemFontBox->setChecked(useSystemFont);
  QFont shownFont = systemFont;
  if(!settings->fontFamily().isEmpty()){ shownFont.setFamily(settings->fontFamily()); }
  fontFamilyBox->setCurrentFont(shownFont);
  fontSizeBox->setValue(settings->fontSize() > 0 ? settings->fontSize() : qMax(4, systemFont.pointSize()));

  scrollbackBox->setValue(settings->scrollbackLines());
  opacityBox->setChecked(settings->opacityEnabled());
  opacitySlider->setValue(qRound(settings->opacity() * 100));
  identityBox->setChecked(settings->identityColors());
  gitBranchBox->setChecked(settings->showGitBranch());
  gitPromptBox->setChecked(settings->gitBranchInPrompt());
  cursorBlinkBox->setChecked(settings->cursorBlink());
  integrationBox->setChecked(settings->shellIntegration());
  clockBox->setChecked(settings->showClock());
  clockFormatEdit->setText(settings->clockFormat());
  confirmCloseBox->setChecked(settings->confirmClose());
  restoreSessionBox->setChecked(settings->restoreSession());
  updateEnabledParts();

  for(int index = 0; index < 16; index++){ chosenColors[index] = settings->paletteColor(index); }
  chosenColors[rootColorIndex] = settings->rootColor();
  for(int index = 0; index <= rootColorIndex; index++){ showColor(index); }

  sshList->clear();
  const QStringList targets = settings->sshTargets();
  for(const QString &target : targets){ addSshTarget(target); }

  historyBox->setChecked(settings->historyEnabled());
  historyDirectoryEdit->setText(settings->historyDirectory());
  qint64 size = HistorySearch::directorySize(settings->historyDirectory());
  historySizeLabel->setText(tr("Space used by the history files: %1").arg(QLocale().formattedDataSize(size)));
}

void ConfigDialog::showColor(int index){
  //The button shows the color that the terminal uses.
  //This is the chosen color or, if there is none, the built-in color.
  QColor shown = chosenColors[index];
  if(!shown.isValid()){
    TerminalOptions defaults = TerminalOptions::defaults(QApplication::palette());
    shown = (index == rootColorIndex) ? defaults.rootColor : defaults.palette[index];
  }
  QPixmap swatch(48, 16);
  swatch.fill(shown);
  colorButtons[index]->setIcon(QIcon(swatch));
  colorButtons[index]->setIconSize(swatch.size());
  colorButtons[index]->setToolTip(chosenColors[index].isValid() ? shown.name() : tr("%1 (built-in)").arg(shown.name()));
}
