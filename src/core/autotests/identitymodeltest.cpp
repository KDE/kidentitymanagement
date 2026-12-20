// SPDX-FileCopyrightText: 2023 Claudio Cambra <claudio.cambra@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "identitymodeltest.h"

#include <QStandardPaths>
#include <QTest>

#include <KIdentityManagementCore/Identity>
#include <KIdentityManagementCore/IdentityModel>
#include <KIdentityManagementCore/IdentityTreeModel>

using namespace Qt::Literals::StringLiterals;
using namespace KIdentityManagementCore;

namespace
{
const auto i1Name = u"Test1"_s;
const auto i1Email = u"firstname.lastname@example.com"_s;

void cleanupIdentities(std::unique_ptr<IdentityManager> &manager)
{
    QVERIFY(manager);
    // It is picking up identities from older tests sometimes, so cleanup
    // Note this will always leave at least one identity -- remove later
    while (manager->identities().count() > 1) {
        QVERIFY(manager->removeIdentity(manager->identities().at(0)));
        manager->commit();
    }
}
}

QTEST_GUILESS_MAIN(IdentityModelTester)

void IdentityModelTester::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    manager = std::make_unique<IdentityManager>();

    cleanupIdentities(manager);
    QCOMPARE(manager->identities().count(), 1); // Can't remove all identities

    {
        auto &i1 = manager->newFromScratch(i1Name);
        i1.setPrimaryEmailAddress(i1Email);
        i1.setEmailAliases(QStringList{u"firstname@example.com"_s, u"lastname@example.com"_s});
    }

    {
        auto &i2 = manager->newFromScratch(u"Test2"_s);
        i2.setPrimaryEmailAddress(u"test@test.de"_s);
    }

    // Remove the first identity, which we couldn't remove above
    QVERIFY(manager->removeIdentity(manager->identities().at(0)));

    manager->commit();
    QCOMPARE(manager->identities().count(), 2);
}

void IdentityModelTester::testModelCount()
{
    IdentityModel model;
    QCOMPARE(model.rowCount(), 2);
}

void IdentityModelTester::testModelData()
{
    IdentityModel model;
    const auto &i1 = IdentityManager::self()->modifyIdentityForName(i1Name);
    const auto i1Index = model.index(0, 0);
    QCOMPARE(i1Index.data(IdentityModel::IdentityNameRole), i1Name);
    QCOMPARE(i1Index.data(IdentityModel::EmailRole), i1Email);
    QCOMPARE(i1Index.data(IdentityModel::UoidRole).toUInt(), i1.uoid());
}

void IdentityModelTester::testEmailFromUoid()
{
    IdentityModel model;
    const auto &i1 = IdentityManager::self()->modifyIdentityForName(i1Name);
    QCOMPARE(model.email(i1.uoid()), i1Email);
}

void IdentityModelTester::testInlineRename()
{
    IdentityTreeModel model(manager.get());
    const uint id = manager->modifyIdentityForName(u"Test2"_s).uoid();
    const auto index = model.index(model.uoidIndex(id), IdentityTreeModel::IdentityNameRole);
    QVERIFY(!model.setData(index, i1Name, Qt::EditRole));
    QVERIFY(!model.setData(index, u"  Test1  "_s, Qt::EditRole));
    QVERIFY(!model.setData(index, u"  "_s, Qt::EditRole));
    QCOMPARE(index.data().toString(), u"Test2"_s);
    QVERIFY(!manager->hasPendingChanges());

    // Existing duplicate names must still be editable.
    manager->modifyIdentityForUoid(id).setIdentityName(i1Name);
    manager->commit();
    QVERIFY(model.setData(model.index(model.uoidIndex(id), IdentityTreeModel::IdentityNameRole), u"Test2"_s, Qt::EditRole));
    QCOMPARE(manager->identityForUoid(id).identityName(), u"Test2"_s);
}

void IdentityModelTester::testRemoveIdentityForUoid()
{
    const uint first = manager->modifyIdentityForName(i1Name).uoid();
    const uint second = manager->newFromScratch(i1Name).uoid();
    manager->commit();
    QVERIFY(!manager->removeIdentityForUoid(0));
    QVERIFY(manager->removeIdentityForUoid(second));
    QVERIFY(!manager->removeIdentityForUoid(second));
    manager->commit();
    QVERIFY(!manager->identityForUoid(first).isNull());
    QVERIFY(manager->identityForUoid(second).isNull());

    const uint other = manager->modifyIdentityForName(u"Test2"_s).uoid();
    QVERIFY(manager->setAsDefault(first));
    QVERIFY(manager->removeIdentityForUoid(first));
    QVERIFY(!manager->removeIdentityForUoid(other));
    manager->commit();
    QCOMPARE(manager->defaultIdentity().uoid(), other);
}

#include "moc_identitymodeltest.cpp"
