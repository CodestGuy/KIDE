#include "kstars/KStarCollectionModel.h"

#include "oj/LuoguDifficultyPalette.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QUrl>

#include <algorithm>

KStarSkinListModel::KStarSkinListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int KStarSkinListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_skins.size();
}

QVariant KStarSkinListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_skins.size())
        return {};
    const KStarSkin &skin = m_skins.at(index.row());
    switch (role) {
    case SkinIdRole: return skin.id;
    case ColorRole: return skin.color;
    case KindRole: return skin.kind;
    case AssetRole: return skin.asset;
    case ThumbnailRole: return skin.thumbnail;
    case CountRole: return skin.count;
    case OwnedRole: return skin.count > 0;
    default: return {};
    }
}

QHash<int, QByteArray> KStarSkinListModel::roleNames() const
{
    return {
        {SkinIdRole, "skinId"},
        {ColorRole, "color"},
        {KindRole, "kind"},
        {AssetRole, "asset"},
        {ThumbnailRole, "thumbnail"},
        {CountRole, "count"},
        {OwnedRole, "owned"},
    };
}

void KStarSkinListModel::setSkins(QVector<KStarSkin> skins)
{
    beginResetModel();
    m_skins = std::move(skins);
    endResetModel();
}

void KStarSkinListModel::applyCounts(const QHash<QString, int> &counts)
{
    if (m_skins.isEmpty())
        return;
    for (KStarSkin &skin : m_skins)
        skin.count = counts.value(skin.id, 0);
    emit dataChanged(index(0, 0), index(m_skins.size() - 1, 0),
                     {CountRole, OwnedRole});
}

void KStarSkinListModel::clearCounts()
{
    applyCounts({});
}

int KStarSkinListModel::totalCount() const
{
    int total = 0;
    for (const KStarSkin &skin : m_skins)
        total += skin.count;
    return total;
}

KStarCategoryModel::KStarCategoryModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int KStarCategoryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_categories.size();
}

QVariant KStarCategoryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_categories.size())
        return {};
    const Category &category = m_categories.at(index.row());
    switch (role) {
    case ColorRole: return category.color;
    case ColorHexRole: return category.hex;
    case SkinsRole: return QVariant::fromValue(static_cast<QObject *>(category.skins));
    default: return {};
    }
}

QHash<int, QByteArray> KStarCategoryModel::roleNames() const
{
    return {
        {ColorRole, "color"},
        {ColorHexRole, "colorHex"},
        {SkinsRole, "skins"},
    };
}

void KStarCategoryModel::appendCategory(const QString &color, const QString &hex,
                                        KStarSkinListModel *skins)
{
    beginInsertRows({}, m_categories.size(), m_categories.size());
    m_categories.append({color, hex, skins});
    endInsertRows();
}

KStarCollectionModel::KStarCollectionModel(QObject *parent)
    : QObject(parent)
{
    loadCatalog();
}

QString KStarCollectionModel::resolveAsset(const QString &path)
{
    if (path.isEmpty() || path.startsWith(QStringLiteral("qrc:"))
            || path.startsWith(QStringLiteral(":/"))
            || path.startsWith(QStringLiteral("file:"))) {
        return path;
    }
    const QString absolute = QDir(QCoreApplication::applicationDirPath()).filePath(path);
    return QUrl::fromLocalFile(absolute).toString();
}

void KStarCollectionModel::setError(const QString &message)
{
    if (m_lastError == message)
        return;
    m_lastError = message;
    emit lastErrorChanged();
}

void KStarCollectionModel::loadCatalog()
{
    const QString external = QDir(QCoreApplication::applicationDirPath())
        .filePath(QStringLiteral("assets/kstars/catalog.json"));
    QFile file(external);
    if (!file.exists())
        file.setFileName(QStringLiteral(":/kstars/catalog.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        setError(QStringLiteral("K 星素材目录不可用"));
        return;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setError(QStringLiteral("K 星素材目录格式错误"));
        return;
    }
    const QJsonObject root = document.object();
    const QJsonArray skins = root.value(QStringLiteral("skins")).toArray();
    const QStringList colors = {
        QStringLiteral("gray"), QStringLiteral("red"), QStringLiteral("orange"),
        QStringLiteral("yellow"), QStringLiteral("green"), QStringLiteral("cyan"),
        QStringLiteral("blue"), QStringLiteral("purple"), QStringLiteral("black")
    };

    QHash<QString, QVector<KStarSkin>> grouped;
    for (const QJsonValue &value : skins) {
        const QJsonObject object = value.toObject();
        KStarSkin skin;
        skin.id = object.value(QStringLiteral("id")).toString();
        skin.color = object.value(QStringLiteral("color")).toString();
        skin.kind = object.value(QStringLiteral("kind")).toString();
        skin.asset = resolveAsset(object.value(QStringLiteral("asset")).toString());
        skin.thumbnail = resolveAsset(object.value(QStringLiteral("thumbnail")).toString());
        if (skin.id.isEmpty() || skin.color.isEmpty()
                || !colors.contains(skin.color)) {
            continue;
        }
        if (m_skins.contains(skin.id))
            continue;
        m_skins.insert(skin.id, skin);
        m_order.append(skin.id);
        grouped[skin.color].append(skin);
    }

    for (const QString &color : colors) {
        auto *model = new KStarSkinListModel(this);
        model->setSkins(grouped.value(color));
        m_skinModels.append(model);
        m_categories.appendCategory(color,
                                    LuoguDifficultyPalette::hex(
                                        colors.indexOf(color)),
                                    model);
    }
    m_version = root.value(QStringLiteral("version")).toString();
    m_loaded = true;
    emit catalogChanged();
}

QString KStarCollectionModel::assetForSkin(const QString &skinId) const
{
    return m_skins.value(skinId).asset;
}

QString KStarCollectionModel::thumbnailForSkin(const QString &skinId) const
{
    return m_skins.value(skinId).thumbnail;
}

QString KStarCollectionModel::kindForSkin(const QString &skinId) const
{
    return m_skins.value(skinId).kind;
}

QString KStarCollectionModel::plainAssetForColor(const QString &color) const
{
    const QString id = QStringLiteral("kstar:plain:%1").arg(color);
    const QString asset = m_skins.value(id).asset;
    if (!asset.isEmpty())
        return asset;
    return QStringLiteral("qrc:/qt/qml/KIDE/qml/components/ac/assets/plain_%1.png")
        .arg(color);
}

void KStarCollectionModel::applyCollection(const QJsonObject &root)
{
    QHash<QString, int> counts;
    const QJsonArray items = root.value(QStringLiteral("items")).toArray();
    for (const QJsonValue &value : items) {
        const QJsonObject item = value.toObject();
        const QString skinId = item.value(QStringLiteral("skinId")).toString();
        const int count = item.value(QStringLiteral("count")).toInt();
        if (!skinId.isEmpty() && count > 0)
            counts.insert(skinId, count);
    }
    for (KStarSkinListModel *model : m_skinModels)
        model->applyCounts(counts);
    int total = 0;
    for (int count : counts)
        total += count;
    m_totalOwned = total;
    setError({});
    emit collectionChanged();
}

void KStarCollectionModel::clearCounts()
{
    for (KStarSkinListModel *model : m_skinModels)
        model->clearCounts();
    m_totalOwned = 0;
    emit collectionChanged();
}

void KStarCollectionModel::applyFixture(int count)
{
    // Test-only visual fixture.  It is invoked only by --kstars-fixture and is
    // never used by the real account/server path.
    QHash<QString, int> counts;
    const int limit = std::max(0, count);
    for (int index = 0; index < m_order.size() && index < limit; ++index) {
        const QString &id = m_order.at(index);
        counts.insert(id, 1 + (index / 9));
    }
    for (KStarSkinListModel *model : m_skinModels)
        model->applyCounts(counts);
    m_totalOwned = 0;
    for (int value : counts)
        m_totalOwned += value;
    emit collectionChanged();
}
