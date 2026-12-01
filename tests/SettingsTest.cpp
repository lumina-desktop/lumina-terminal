//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include <QtTest>

#include "Settings.h"
#include "TerminalFactory.h"

class SettingsTest : public QObject{
	Q_OBJECT
private slots:
	void defaults();
	void valuesAreSavedAndReadBack();
	void changedOnlyOnRealChange();
	void valuesAreKeptInRange();
	void optionsFollowSettings();
	void builtInColorsFitTheTheme();
};

void SettingsTest::builtInColorsFitTheTheme(){
  QPalette dark;
  dark.setColor(QPalette::Base, QColor("#16181a"));
  dark.setColor(QPalette::Text, QColor("#eff0f1"));
  QPalette light;
  light.setColor(QPalette::Base, QColor("#ffffff"));
  light.setColor(QPalette::Text, QColor("#232627"));
  TerminalOptions onDark = TerminalOptions::defaults(dark);
  TerminalOptions onLight = TerminalOptions::defaults(light);
  QCOMPARE(onDark.background, QColor("#16181a"));
  QCOMPARE(onLight.background, QColor("#ffffff"));
  //Each color except "black" and "white" must have a clear contrast with the background of its theme.
  for(int index = 0; index < 16; index++){
    if(index == 0 || index == 7 || index == 8 || index == 15){ continue; }
    QVERIFY2(onDark.palette[index].lightness() - onDark.background.lightness() > 60, qPrintable(QString::number(index)));
    QVERIFY2(onLight.background.lightness() - onLight.palette[index].lightness() > 60, qPrintable(QString::number(index)));
  }
  //On a light background, "white" text must also stay readable.
  QVERIFY(onLight.background.lightness() - onLight.palette[7].lightness() > 60);
  QVERIFY(onLight.background.lightness() - onLight.palette[15].lightness() > 60);
}

void SettingsTest::defaults(){
  QTemporaryDir directory;
  Settings settings(directory.path() + "/test.conf");
  QVERIFY(settings.fontFamily().isEmpty());
  QCOMPARE(settings.fontSize(), 0);
  QCOMPARE(settings.scrollbackLines(), 1000);
  QVERIFY(!settings.opacityEnabled());
  QVERIFY(settings.identityColors());
  QVERIFY(settings.shellIntegration());
  QVERIFY(settings.showClock());
  QCOMPARE(settings.clockFormat(), QString("HH:mm"));
  QVERIFY(settings.confirmClose());
}

void SettingsTest::valuesAreSavedAndReadBack(){
  QTemporaryDir directory;
  QString file = directory.path() + "/test.conf";
  {
    Settings settings(file);
    settings.setFontFamily("DejaVu Sans Mono");
    settings.setFontSize(14);
    settings.setScrollbackLines(5000);
    settings.setOpacityEnabled(true);
    settings.setOpacity(0.5);
    settings.setIdentityColors(false);
    settings.setShellIntegration(false);
    settings.setShowClock(false);
    settings.setClockFormat("hh:mm AP");
    settings.setConfirmClose(false);
  }
  Settings settings(file);
  QCOMPARE(settings.fontFamily(), QString("DejaVu Sans Mono"));
  QCOMPARE(settings.fontSize(), 14);
  QCOMPARE(settings.scrollbackLines(), 5000);
  QVERIFY(settings.opacityEnabled());
  QCOMPARE(settings.opacity(), 0.5);
  QVERIFY(!settings.identityColors());
  QVERIFY(!settings.shellIntegration());
  QVERIFY(!settings.showClock());
  QCOMPARE(settings.clockFormat(), QString("hh:mm AP"));
  QVERIFY(!settings.confirmClose());
}

void SettingsTest::changedOnlyOnRealChange(){
  QTemporaryDir directory;
  QString file = directory.path() + "/test.conf";
  {
    Settings settings(file);
    QSignalSpy spy(&settings, &Settings::changed);
    settings.setScrollbackLines(2000);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toString(), QString("scrollback/lines"));
    settings.setScrollbackLines(2000);
    QCOMPARE(spy.count(), 1);
    settings.setShowClock(false);
    QCOMPARE(spy.count(), 2);
  }
  //The result is the same after the program read the values back from the file as text.
  Settings settings(file);
  QSignalSpy spy(&settings, &Settings::changed);
  settings.setScrollbackLines(2000);
  settings.setShowClock(false);
  QCOMPARE(spy.count(), 0);
}

void SettingsTest::valuesAreKeptInRange(){
  QTemporaryDir directory;
  Settings settings(directory.path() + "/test.conf");
  settings.setScrollbackLines(-5);
  QCOMPARE(settings.scrollbackLines(), 0);
  settings.setOpacity(5.0);
  QCOMPARE(settings.opacity(), 1.0);
  settings.setOpacity(0.0);
  QCOMPARE(settings.opacity(), 0.1);
}

void SettingsTest::optionsFollowSettings(){
  QTemporaryDir directory;
  Settings settings(directory.path() + "/test.conf");
  QPalette palette;
  TerminalOptions options = TerminalFactory::options(&settings, palette);
  QCOMPARE(options.scrollbackLines, 1000);
  QCOMPARE(options.opacity, 1.0);
  QVERIFY(options.identityColors);
  QCOMPARE(options.foreground, palette.color(QPalette::Active, QPalette::Text));
  //The tests run from the build directory. As a result, the program finds the scripts of the source tree.
  QVERIFY(options.shellIntegrationDirectory.endsWith("/shell-integration"));

  settings.setFontFamily("DejaVu Sans Mono");
  settings.setFontSize(15);
  settings.setScrollbackLines(42);
  settings.setOpacityEnabled(true);
  settings.setOpacity(0.6);
  settings.setIdentityColors(false);
  settings.setShellIntegration(false);
  options = TerminalFactory::options(&settings, palette);
  QCOMPARE(options.font.family(), QString("DejaVu Sans Mono"));
  QCOMPARE(options.font.pointSize(), 15);
  QCOMPARE(options.scrollbackLines, 42);
  QCOMPARE(options.opacity, 0.6);
  QVERIFY(!options.identityColors);
  QVERIFY(options.shellIntegrationDirectory.isEmpty());
  //The opacity value applies only when the opacity is on.
  settings.setOpacityEnabled(false);
  QCOMPARE(TerminalFactory::options(&settings, palette).opacity, 1.0);
}

QTEST_MAIN(SettingsTest)
#include "SettingsTest.moc"
