#include "kstars/KStarCollectionModel.h"

#include <QAbstractItemModel>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QUrl>
#include <QtTest>

class KStarCollectionModelTest : public QObject
{
    Q_OBJECT

private slots:
    void loadsAllOfficialSlotsInNineColorOrder()
    {
        KStarCollectionModel model;
        QVERIFY2(model.lastError().isEmpty(), qPrintable(model.lastError()));
        QCOMPARE(model.catalogVersion(), QStringLiteral("2026-11-14.1"));
        auto *categories = qobject_cast<QAbstractItemModel *>(model.categories());
        QVERIFY(categories);
        QCOMPARE(categories->rowCount(), 9);
        const QStringList colors = {
            QStringLiteral("gray"), QStringLiteral("red"),
            QStringLiteral("orange"), QStringLiteral("yellow"),
            QStringLiteral("green"), QStringLiteral("cyan"),
            QStringLiteral("blue"), QStringLiteral("purple"),
            QStringLiteral("black")
        };
        int total = 0;
        for (int row = 0; row < 9; ++row) {
            QCOMPARE(categories->data(categories->index(row, 0),
                                      KStarCategoryModel::ColorRole).toString(),
                     colors.at(row));
            auto *skins = categories->data(categories->index(row, 0),
                                           KStarCategoryModel::SkinsRole)
                              .value<QObject *>();
            auto *skinModel = qobject_cast<QAbstractItemModel *>(skins);
            QVERIFY(skinModel);
            QVERIFY(skinModel->rowCount() > 0);
            total += skinModel->rowCount();
            QCOMPARE(skinModel->data(skinModel->index(0, 0),
                                     KStarSkinListModel::SkinIdRole).toString(),
                     QStringLiteral("kstar:plain:%1").arg(colors.at(row)));
            QCOMPARE(skinModel->data(skinModel->index(0, 0),
                                     KStarSkinListModel::OwnedRole).toBool(),
                     false);
        }
        QCOMPARE(total, 103);
    }

    void appliesServerAggregationAndMergesCounts()
    {
        KStarCollectionModel model;
        QJsonArray items;
        items.append(QJsonObject{{QStringLiteral("skinId"),
                                  QStringLiteral("kstar:plain:red")},
                                 {QStringLiteral("count"), 2}});
        items.append(QJsonObject{{QStringLiteral("skinId"),
                                  QStringLiteral("kstar:special:red:000001")},
                                 {QStringLiteral("count"), 3}});
        model.applyCollection(QJsonObject{{QStringLiteral("catalogVersion"),
                                           QStringLiteral("2026-11-14.1")},
                                          {QStringLiteral("items"), items}});
        QCOMPARE(model.totalOwned(), 5);
        auto *categories = qobject_cast<QAbstractItemModel *>(model.categories());
        QVERIFY(categories);
        auto *red = categories->data(categories->index(1, 0),
                                     KStarCategoryModel::SkinsRole)
                        .value<QObject *>();
        auto *skinModel = qobject_cast<QAbstractItemModel *>(red);
        QVERIFY(skinModel);
        QCOMPARE(skinModel->data(skinModel->index(0, 0),
                                 KStarSkinListModel::CountRole).toInt(), 2);
        QCOMPARE(skinModel->data(skinModel->index(1, 0),
                                 KStarSkinListModel::CountRole).toInt(), 3);
        QCOMPARE(skinModel->data(skinModel->index(2, 0),
                                 KStarSkinListModel::CountRole).toInt(), 0);
        QVERIFY(skinModel->data(skinModel->index(0, 0),
                                KStarSkinListModel::OwnedRole).toBool());

        model.clearCounts();
        QCOMPARE(model.totalOwned(), 0);
        QCOMPARE(skinModel->data(skinModel->index(0, 0),
                                 KStarSkinListModel::OwnedRole).toBool(), false);
    }

    void resolvesStableAssetsWithoutChangingIdentity()
    {
        KStarCollectionModel model;
        const QString plain = model.assetForSkin(QStringLiteral("kstar:plain:gray"));
        QVERIFY(plain.startsWith(QStringLiteral("qrc:/")));
        const QString special = model.assetForSkin(
            QStringLiteral("kstar:special:red:000001"));
        QVERIFY(special.startsWith(QStringLiteral("file:")));
        QVERIFY(QFileInfo(QUrl(special).toLocalFile()).exists());
        const QString thumb = model.thumbnailForSkin(
            QStringLiteral("kstar:special:red:000001"));
        QVERIFY(thumb.startsWith(QStringLiteral("file:")));
        QVERIFY(QFileInfo(QUrl(thumb).toLocalFile()).exists());
        QCOMPARE(model.assetForSkin(QStringLiteral("not:a:skin")), QString());
        QCOMPARE(model.kindForSkin(QStringLiteral("kstar:plain:red")),
                 QStringLiteral("plain"));
        QCOMPARE(model.kindForSkin(QStringLiteral("kstar:special:red:000001")),
                 QStringLiteral("special"));
        QCOMPARE(model.kindForSkin(QStringLiteral("not:a:skin")), QString());
    }
};

QTEST_GUILESS_MAIN(KStarCollectionModelTest)
#include "tst_kstarcollection.moc"
