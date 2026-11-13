#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

struct KStarSkin {
    QString id;
    QString color;
    QString kind;
    QString asset;
    QString thumbnail;
    int count = 0;
};

class KStarSkinListModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles {
        SkinIdRole = Qt::UserRole + 1,
        ColorRole,
        KindRole,
        AssetRole,
        ThumbnailRole,
        CountRole,
        OwnedRole,
    };

    explicit KStarSkinListModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setSkins(QVector<KStarSkin> skins);
    void applyCounts(const QHash<QString, int> &counts);
    void clearCounts();
    int totalCount() const;

private:
    QVector<KStarSkin> m_skins;
};

class KStarCategoryModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles { ColorRole = Qt::UserRole + 1, ColorHexRole, SkinsRole };
    explicit KStarCategoryModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void appendCategory(const QString &color, const QString &hex,
                        KStarSkinListModel *skins);

private:
    struct Category {
        QString color;
        QString hex;
        KStarSkinListModel *skins;
    };
    QVector<Category> m_categories;
};

class KStarCollectionModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QObject *categories READ categories CONSTANT)
    Q_PROPERTY(QString catalogVersion READ catalogVersion NOTIFY catalogChanged)
    Q_PROPERTY(int totalOwned READ totalOwned NOTIFY collectionChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit KStarCollectionModel(QObject *parent = nullptr);

    QObject *categories() { return &m_categories; }
    QString catalogVersion() const { return m_version; }
    int totalOwned() const { return m_totalOwned; }
    QString lastError() const { return m_lastError; }

    void applyCollection(const QJsonObject &root);
    void clearCounts();
    Q_INVOKABLE void applyFixture(int count);
    Q_INVOKABLE QString assetForSkin(const QString &skinId) const;
    Q_INVOKABLE QString thumbnailForSkin(const QString &skinId) const;
    Q_INVOKABLE QString kindForSkin(const QString &skinId) const;
    Q_INVOKABLE QString plainAssetForColor(const QString &color) const;

signals:
    void catalogChanged();
    void collectionChanged();
    void lastErrorChanged();

private:
    void loadCatalog();
    void setError(const QString &message);
    static QString resolveAsset(const QString &path);

    KStarCategoryModel m_categories;
    QHash<QString, KStarSkin> m_skins;
    QStringList m_order;
    QVector<KStarSkinListModel *> m_skinModels;
    QString m_version;
    QString m_lastError;
    int m_totalOwned = 0;
    bool m_loaded = false;
};
