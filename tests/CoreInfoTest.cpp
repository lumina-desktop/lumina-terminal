//===========================================
//  Lumina-DE source code
//  Copyright (c) 2026, Lumina Developers
//  Available under the 3-clause BSD license
//  See the LICENSE file for full details
//===========================================
#include <QtTest>

#include "CoreInfo.h"

class CoreInfoTest : public QObject{
	Q_OBJECT
private slots:
	void versionHasThreeParts();
	void emulatorCanBeCreated();
};

void CoreInfoTest::versionHasThreeParts(){
  QStringList parts = CoreInfo::libvtermVersion().split(".");
  QCOMPARE(parts.length(), 3);
}

void CoreInfoTest::emulatorCanBeCreated(){
  QVERIFY(CoreInfo::emulatorSelfCheck());
}

QTEST_APPLESS_MAIN(CoreInfoTest)
#include "CoreInfoTest.moc"
