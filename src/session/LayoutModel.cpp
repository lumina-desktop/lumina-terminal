//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include "LayoutModel.h"

#include <QJsonArray>

//The format version of the saved file. Increase it when the format changes and old code cannot read the new format.
static const int formatVersion = 1;

QJsonObject SplitNode::toJson() const{
  QJsonObject object;
  if(isTerminal){
    object["type"] = "terminal";
    object["directory"] = directory;
    if(!command.isEmpty()){ object["command"] = command; }
    return object;
  }
  object["type"] = "split";
  object["direction"] = sideBySide ? "side-by-side" : "stacked";
  QJsonArray sizeArray;
  for(int size : sizes){ sizeArray.append(size); }
  object["sizes"] = sizeArray;
  QJsonArray childArray;
  for(const SplitNode &child : children){ childArray.append(child.toJson()); }
  object["children"] = childArray;
  return object;
}

SplitNode SplitNode::fromJson(const QJsonObject &object){
  SplitNode node;
  if(object["type"].toString() != "split"){
    node.isTerminal = true;
    node.directory = object["directory"].toString();
    node.command = object["command"].toString();
    //Older versions of the program saved only ssh commands, with the key "ssh".
    if(node.command.isEmpty()){ node.command = object["ssh"].toString(); }
    return node;
  }
  node.isTerminal = false;
  node.sideBySide = (object["direction"].toString() != "stacked");
  const QJsonArray sizeArray = object["sizes"].toArray();
  for(const QJsonValue &value : sizeArray){ node.sizes << value.toInt(); }
  const QJsonArray childArray = object["children"].toArray();
  for(const QJsonValue &value : childArray){ node.children << SplitNode::fromJson(value.toObject()); }
  //A split without children is not correct (the file has damage). The function then gives one terminal.
  if(node.children.isEmpty()){
    node = SplitNode();
  }
  return node;
}

int SplitNode::terminalCount() const{
  if(isTerminal){ return 1; }
  int count = 0;
  for(const SplitNode &child : children){ count += child.terminalCount(); }
  return count;
}

QJsonObject SessionLayout::toJson() const{
  QJsonArray windowArray;
  for(const WindowLayout &window : windows){
    QJsonArray tabArray;
    for(const TabLayout &tab : window.tabs){
      QJsonObject tabObject;
      tabObject["root"] = tab.root.toJson();
      tabArray.append(tabObject);
    }
    QJsonObject windowObject;
    windowObject["width"] = window.width;
    windowObject["height"] = window.height;
    windowObject["currentTab"] = window.currentTab;
    windowObject["tabs"] = tabArray;
    windowArray.append(windowObject);
  }
  QJsonObject object;
  object["version"] = formatVersion;
  object["windows"] = windowArray;
  return object;
}

SessionLayout SessionLayout::fromJson(const QJsonObject &object){
  SessionLayout layout;
  //The function does not try to read a file with a different format version (for example from a newer program version).
  if(object["version"].toInt() != formatVersion){ return layout; }
  const QJsonArray windowArray = object["windows"].toArray();
  for(const QJsonValue &windowValue : windowArray){
    QJsonObject windowObject = windowValue.toObject();
    WindowLayout window;
    window.width = windowObject["width"].toInt();
    window.height = windowObject["height"].toInt();
    window.currentTab = windowObject["currentTab"].toInt();
    const QJsonArray tabArray = windowObject["tabs"].toArray();
    for(const QJsonValue &tabValue : tabArray){
      TabLayout tab;
      tab.root = SplitNode::fromJson(tabValue.toObject()["root"].toObject());
      window.tabs << tab;
    }
    //The function does not restore a window that has no tabs.
    if(!window.tabs.isEmpty()){ layout.windows << window; }
  }
  return layout;
}

bool SessionLayout::isEmpty() const{
  return windows.isEmpty();
}
