//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "FindBar.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QToolButton>

FindBar::FindBar(QWidget *parent) : QWidget(parent){
  QLabel *label = new QLabel(tr("Find:"), this);
  textEdit = new QLineEdit(this);
  textEdit->setClearButtonEnabled(true);
  textEdit->setToolTip(tr("Enter: older match. Shift+Enter: newer match. Escape: close."));

  QToolButton *previousButton = new QToolButton(this);
  previousButton->setIcon(QIcon::fromTheme("go-up"));
  previousButton->setText(tr("Older"));
  previousButton->setToolTip(tr("Find the match above (Enter)"));
  QToolButton *nextButton = new QToolButton(this);
  nextButton->setIcon(QIcon::fromTheme("go-down"));
  nextButton->setText(tr("Newer"));
  nextButton->setToolTip(tr("Find the match below (Shift+Enter)"));

  caseBox = new QCheckBox(tr("Match case"), this);
  resultLabel = new QLabel(this);

  QToolButton *historyButton = new QToolButton(this);
  historyButton->setText(tr("Search saved history..."));
  historyButton->setToolTip(tr("Search the history files for text that is no longer in the scrollback"));
  QToolButton *closeButton = new QToolButton(this);
  closeButton->setIcon(QIcon::fromTheme("window-close"));
  closeButton->setText(tr("Close"));
  closeButton->setAutoRaise(true);

  QHBoxLayout *layout = new QHBoxLayout(this);
  layout->setContentsMargins(4, 2, 4, 2);
  layout->addWidget(label);
  layout->addWidget(textEdit, 1);
  layout->addWidget(previousButton);
  layout->addWidget(nextButton);
  layout->addWidget(caseBox);
  layout->addWidget(resultLabel);
  layout->addWidget(historyButton);
  layout->addWidget(closeButton);

  connect(textEdit, &QLineEdit::textEdited, this, &FindBar::textEdited);
  connect(previousButton, &QToolButton::clicked, this, &FindBar::findPrevious);
  connect(nextButton, &QToolButton::clicked, this, &FindBar::findNext);
  connect(caseBox, &QCheckBox::toggled, this, &FindBar::textEdited);
  connect(historyButton, &QToolButton::clicked, this, [this](){ emit historySearchRequested(textEdit->text()); });
  connect(closeButton, &QToolButton::clicked, this, &FindBar::closeBar);
}

void FindBar::activate(){
  this->show();
  textEdit->setFocus();
  textEdit->selectAll();
}

void FindBar::showResult(bool found){
  resultLabel->setText((found || textEdit->text().isEmpty()) ? QString() : tr("Not found"));
}

QString FindBar::text() const{
  return textEdit->text();
}

// === PROTECTED ===
void FindBar::keyPressEvent(QKeyEvent *event){
  if(event->key() == Qt::Key_Escape){
    closeBar();
    return;
  }
  if(event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter){
    if(event->modifiers() & Qt::ShiftModifier){ findNext(); }
    else{ findPrevious(); }
    return;
  }
  QWidget::keyPressEvent(event);
}

// === PRIVATE SLOTS ===
void FindBar::textEdited(){
  //Do a search each time the user changes the text. The search starts at the newest text and goes up.
  if(textEdit->text().isEmpty()){
    resultLabel->clear();
    return;
  }
  emit findRequested(textEdit->text(), true, caseBox->isChecked());
}

void FindBar::findPrevious(){
  emit findRequested(textEdit->text(), true, caseBox->isChecked());
}

void FindBar::findNext(){
  emit findRequested(textEdit->text(), false, caseBox->isChecked());
}

void FindBar::closeBar(){
  this->hide();
  emit closed();
}
