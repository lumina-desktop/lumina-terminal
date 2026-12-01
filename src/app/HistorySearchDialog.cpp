//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "HistorySearchDialog.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QVBoxLayout>

#include "HistorySearch.h"

//The dialog does not show more matches than this limit.
//If there are more matches, the user must make the text more exact.
static const int matchLimit = 500;

HistorySearchDialog::HistorySearchDialog(Settings *programSettings, const QString &text, QWidget *parent) : QDialog(parent){
  settings = programSettings;
  this->setWindowTitle(tr("Search Saved History"));
  this->resize(800, 500);

  textEdit = new QLineEdit(text, this);
  QPushButton *searchButton = new QPushButton(tr("Search"), this);
  searchButton->setDefault(true);
  QHBoxLayout *searchRow = new QHBoxLayout();
  searchRow->addWidget(textEdit, 1);
  searchRow->addWidget(searchButton);

  results = new QTreeWidget(this);
  results->setHeaderLabels(QStringList() << tr("File") << tr("Line") << tr("Text"));
  results->setRootIsDecorated(false);
  results->setAlternatingRowColors(true);
  results->header()->setStretchLastSection(true);

  statusLabel = new QLabel(this);
  statusLabel->setWordWrap(true);
  QPushButton *copyButton = new QPushButton(tr("Copy Line"), this);
  QPushButton *closeButton = new QPushButton(tr("Close"), this);
  QHBoxLayout *buttonRow = new QHBoxLayout();
  buttonRow->addWidget(statusLabel, 1);
  buttonRow->addWidget(copyButton);
  buttonRow->addWidget(closeButton);

  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->addLayout(searchRow);
  layout->addWidget(results, 1);
  layout->addLayout(buttonRow);

  connect(searchButton, &QPushButton::clicked, this, &HistorySearchDialog::search);
  connect(textEdit, &QLineEdit::returnPressed, this, &HistorySearchDialog::search);
  connect(copyButton, &QPushButton::clicked, this, &HistorySearchDialog::copyCurrentLine);
  connect(results, &QTreeWidget::itemDoubleClicked, this, &HistorySearchDialog::copyCurrentLine);
  connect(closeButton, &QPushButton::clicked, this, &HistorySearchDialog::accept);

  if(!text.isEmpty()){ search(); }
  else if(!QDir(settings->historyDirectory()).exists()){
    statusLabel->setText(tr("No history has been saved yet. Saving is switched on in the settings."));
  }
}

int HistorySearchDialog::resultCount() const{
  return results->topLevelItemCount();
}

void HistorySearchDialog::search(){
  results->clear();
  QString directory = settings->historyDirectory();
  if(!QDir(directory).exists()){
    statusLabel->setText(tr("No history has been saved yet. Saving is switched on in the settings."));
    return;
  }
  const QList<HistoryMatch> matches = HistorySearch::search(directory, textEdit->text(), matchLimit);
  for(const HistoryMatch &match : matches){
    QTreeWidgetItem *item = new QTreeWidgetItem(results);
    item->setText(0, QFileInfo(match.file).fileName());
    item->setToolTip(0, match.file);
    item->setText(1, QString::number(match.lineNumber));
    item->setText(2, match.text);
  }
  results->resizeColumnToContents(0);
  results->resizeColumnToContents(1);
  if(matches.length() >= matchLimit){
    statusLabel->setText(tr("The first %1 matches in %2 are shown. Make the text more exact to see fewer.").arg(matchLimit).arg(directory));
  }else{
    statusLabel->setText(tr("%1 matches in %2").arg(matches.length()).arg(directory));
  }
}

void HistorySearchDialog::copyCurrentLine(){
  QTreeWidgetItem *item = results->currentItem();
  if(item == nullptr){ return; }
  QApplication::clipboard()->setText(item->text(2));
}
