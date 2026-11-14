#include "topics/TopicGraphModel.h"

#include <QJsonValue>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace {
constexpr qreal kRootRadius = 58.0;
constexpr qreal kLevelOneRadius = 46.0;
constexpr qreal kDeepRadius = 35.0;
constexpr qreal kNodeGap = 34.0;

qreal jitterFor(const QString &id, int salt)
{
    const uint hash = qHash(id) + static_cast<uint>(salt) * 2654435761u;
    return (static_cast<qreal>(hash % 1000) / 999.0 - 0.5) * 0.10;
}
} // namespace

TopicGraphModel::TopicGraphModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int TopicGraphModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant TopicGraphModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const Row &row = m_rows.at(index.row());
    switch (role) {
    case NodeIdRole: return row.node.id;
    case ParentIdRole: return row.node.parentId;
    case NameRole: return row.node.name;
    case DescriptionRole: return row.node.description;
    case NodeStateRole: return row.displayState;
    case StatusLabelRole: return statusLabel(row.displayState);
    case UnlockedRole: return row.progress.unlocked;
    case VisibleRole: return row.visible;
    case ExpandedRole: return m_expanded.contains(row.node.id);
    case HasChildrenRole: return !row.childIndexes.isEmpty();
    case IsRootRole: return row.parentIndex < 0;
    case DepthRole: return row.depth;
    case XRole: return row.x;
    case YRole: return row.y;
    case RadiusRole: return row.radius;
    case OwnDoneRole: {
        if (m_fixtureMode && row.node.metadata.contains(QStringLiteral("fixtureDone")))
            return row.node.metadata.value(QStringLiteral("fixtureDone")).toInt();
        return row.progress.ownDone;
    }
    case OwnTotalRole: {
        if (m_fixtureMode && row.node.metadata.contains(QStringLiteral("fixtureTotal")))
            return row.node.metadata.value(QStringLiteral("fixtureTotal")).toInt();
        return row.progress.ownTotal;
    }
    case ChildDoneRole: return row.progress.childDone;
    case ChildTotalRole: return row.progress.childTotal;
    case ProblemCountRole: return row.node.problems.size();
    case NodeIndexRole: return index.row();
    case ParentIndexRole: return row.parentIndex;
    case LockedTextRole:
        return row.progress.unlocked || row.childIndexes.isEmpty()
            ? QString() : QStringLiteral("完成全部子知识点后解锁");
    default: break;
    }
    return {};
}

QHash<int, QByteArray> TopicGraphModel::roleNames() const
{
    return {
        {NodeIdRole, "nodeId"},
        {ParentIdRole, "parentId"},
        {NameRole, "name"},
        {DescriptionRole, "description"},
        {NodeStateRole, "nodeState"},
        {StatusLabelRole, "statusLabel"},
        {UnlockedRole, "unlocked"},
        {VisibleRole, "nodeVisible"},
        {ExpandedRole, "nodeExpanded"},
        {HasChildrenRole, "hasChildren"},
        {IsRootRole, "isRoot"},
        {DepthRole, "nodeDepth"},
        {XRole, "nodeX"},
        {YRole, "nodeY"},
        {RadiusRole, "nodeRadius"},
        {OwnDoneRole, "ownDone"},
        {OwnTotalRole, "ownTotal"},
        {ChildDoneRole, "childDone"},
        {ChildTotalRole, "childTotal"},
        {ProblemCountRole, "problemCount"},
        {NodeIndexRole, "nodeIndex"},
        {ParentIndexRole, "parentIndex"},
        {LockedTextRole, "lockedText"},
    };
}

QVariantList TopicGraphModel::edges() const
{
    QVariantList result;
    for (int i = 0; i < m_rows.size(); ++i) {
        const Row &child = m_rows.at(i);
        if (!child.visible || child.parentIndex < 0)
            continue;
        const Row &parent = m_rows.at(child.parentIndex);
        if (!parent.visible)
            continue;
        QVariantMap edge;
        edge.insert(QStringLiteral("fromIndex"), child.parentIndex);
        edge.insert(QStringLiteral("toIndex"), i);
        edge.insert(QStringLiteral("from"), parent.node.id);
        edge.insert(QStringLiteral("to"), child.node.id);
        result.append(edge);
    }
    return result;
}

void TopicGraphModel::setFixtureMode(bool enabled)
{
    if (m_fixtureMode == enabled)
        return;
    m_fixtureMode = enabled;
    for (Row &row : m_rows)
        row.displayState = stateForRow(row);
    if (!m_rows.isEmpty()) {
        emit dataChanged(index(0), index(m_rows.size() - 1),
                         {NodeStateRole, StatusLabelRole, OwnDoneRole,
                          OwnTotalRole});
    }
    emit fixtureModeChanged();
}

void TopicGraphModel::applyTree(const TopicTree &tree)
{
    beginResetModel();
    m_tree = tree;
    m_rows.clear();
    m_indexById.clear();
    m_expanded.clear();
    if (m_tree.isValid()) {
        m_expanded.insert(m_tree.rootId());
        rebuildRows();
        recomputeVisibility();
        recomputePositions();
    }
    endResetModel();
    emit graphChanged();
}

void TopicGraphModel::clear()
{
    beginResetModel();
    m_tree = TopicTree();
    m_rows.clear();
    m_indexById.clear();
    m_expanded.clear();
    m_solvedKeys.clear();
    endResetModel();
    emit graphChanged();
}

void TopicGraphModel::rebuildRows()
{
    const QStringList order = m_tree.preorder();
    const QVector<TopicProgress> progress = m_tree.computeProgress(m_solvedKeys);
    m_rows.reserve(order.size());
    for (int i = 0; i < order.size(); ++i) {
        Row row;
        row.node = m_tree.nodes().value(order.at(i));
        row.progress = progress.value(i);
        row.displayState = stateForRow(row);
        row.depth = m_tree.depthOf(row.node.id);
        row.parentIndex = -1;
        m_indexById.insert(row.node.id, i);
        m_rows.append(row);
    }
    for (int i = 0; i < m_rows.size(); ++i) {
        Row &row = m_rows[i];
        if (!row.node.parentId.isEmpty())
            row.parentIndex = m_indexById.value(row.node.parentId, -1);
        if (row.parentIndex >= 0)
            m_rows[row.parentIndex].childIndexes.append(i);
    }
}

void TopicGraphModel::recomputeVisibility()
{
    for (int i = 0; i < m_rows.size(); ++i) {
        Row &row = m_rows[i];
        if (row.parentIndex < 0) {
            row.visible = true;
            continue;
        }
        const Row &parent = m_rows.at(row.parentIndex);
        row.visible = parent.visible && m_expanded.contains(parent.node.id);
        row.expanded = m_expanded.contains(row.node.id);
    }
}

void TopicGraphModel::recomputePositions()
{
    if (m_rows.isEmpty())
        return;
    const qreal centerX = m_viewportWidth * 0.5;
    const qreal centerY = m_viewportHeight * 0.52;
    const qreal firstRing = std::max<qreal>(180.0,
        std::min(m_viewportWidth, m_viewportHeight) * 0.30);

    for (int i = 0; i < m_rows.size(); ++i) {
        Row &row = m_rows[i];
        row.radius = row.depth == 0 ? kRootRadius
            : (row.depth == 1 ? kLevelOneRadius : kDeepRadius);
    }

    for (int i = 0; i < m_rows.size(); ++i) {
        Row &row = m_rows[i];
        if (row.parentIndex < 0) {
            row.x = centerX;
            row.y = centerY;
            row.angle = -M_PI / 2.0;
            row.distance = 0.0;
            continue;
        }
        const Row &parent = m_rows.at(row.parentIndex);
        if (parent.parentIndex < 0) {
            const int count = std::max(1, static_cast<int>(parent.childIndexes.size()));
            int position = parent.childIndexes.indexOf(i);
            if (position < 0)
                position = 0;
            row.angle = -M_PI / 2.0 + (2.0 * M_PI * position / count)
                + jitterFor(row.node.id, 7);
            row.distance = firstRing + jitterFor(row.node.id, 11) * 160.0;
        } else {
            const int count = std::max(1, static_cast<int>(parent.childIndexes.size()));
            int position = parent.childIndexes.indexOf(i);
            if (position < 0)
                position = 0;
            const qreal step = row.depth == 2 ? 0.38 : 0.32;
            row.angle = parent.angle + (position - (count - 1) / 2.0) * step
                + jitterFor(row.node.id, 13) * 0.24;
            row.distance = parent.distance + (row.depth == 2 ? 150.0 : 120.0);
        }
        row.x = centerX + std::cos(row.angle) * row.distance;
        row.y = centerY + std::sin(row.angle) * row.distance;
    }

    resolveCollisions();
}

void TopicGraphModel::resolveCollisions()
{
    const qreal left = 62.0;
    const qreal top = 48.0;
    const qreal right = m_viewportWidth - 62.0;
    const qreal bottom = m_viewportHeight - 48.0;
    for (Row &row : m_rows) {
        row.x = std::max(left + row.radius, std::min(right - row.radius, row.x));
        row.y = std::max(top + row.radius, std::min(bottom - row.radius, row.y));
    }

    for (int pass = 0; pass < 24; ++pass) {
        bool moved = false;
        for (int i = 0; i < m_rows.size(); ++i) {
            if (!m_rows.at(i).visible)
                continue;
            for (int j = i + 1; j < m_rows.size(); ++j) {
                if (!m_rows.at(j).visible)
                    continue;
                Row &a = m_rows[i];
                Row &b = m_rows[j];
                qreal dx = b.x - a.x;
                qreal dy = b.y - a.y;
                qreal distance = std::hypot(dx, dy);
                const qreal minimum = a.radius + b.radius + kNodeGap;
                if (distance >= minimum)
                    continue;
                if (distance < 0.5) {
                    dx = 1.0;
                    dy = 0.0;
                    distance = 1.0;
                }
                const qreal overlap = minimum - distance;
                const qreal ux = dx / distance;
                const qreal uy = dy / distance;
                const bool aRoot = a.parentIndex < 0;
                const bool bRoot = b.parentIndex < 0;
                if (aRoot) {
                    b.x += ux * overlap;
                    b.y += uy * overlap;
                } else if (bRoot) {
                    a.x -= ux * overlap;
                    a.y -= uy * overlap;
                } else {
                    a.x -= ux * overlap * 0.5;
                    a.y -= uy * overlap * 0.5;
                    b.x += ux * overlap * 0.5;
                    b.y += uy * overlap * 0.5;
                }
                moved = true;
            }
        }
        for (Row &row : m_rows) {
            row.x = std::max(left + row.radius, std::min(right - row.radius, row.x));
            row.y = std::max(top + row.radius, std::min(bottom - row.radius, row.y));
        }
        if (!moved)
            break;
    }
}

void TopicGraphModel::setViewport(qreal width, qreal height)
{
    if (width <= 1 || height <= 1)
        return;
    if (qFuzzyCompare(width, m_viewportWidth)
            && qFuzzyCompare(height, m_viewportHeight))
        return;
    m_viewportWidth = width;
    m_viewportHeight = height;
    recomputePositions();
    if (!m_rows.isEmpty())
        emit dataChanged(index(0), index(m_rows.size() - 1),
                         {XRole, YRole, RadiusRole});
}

void TopicGraphModel::setSolvedProblems(const QVariantList &problems)
{
    QSet<QString> keys;
    for (const QVariant &value : problems) {
        const QVariantMap item = value.toMap();
        QString oj = item.value(QStringLiteral("oj")).toString();
        QString problemId = item.value(QStringLiteral("problemId")).toString();
        if (problemId.isEmpty())
            problemId = item.value(QStringLiteral("problem_id")).toString();
        if (!oj.isEmpty() && !problemId.isEmpty())
            keys.insert(TopicTree::problemKey(oj, problemId));
    }
    if (keys == m_solvedKeys)
        return;
    m_solvedKeys = keys;
    if (!m_tree.isValid())
        return;
    const QStringList order = m_tree.preorder();
    const QVector<TopicProgress> progress = m_tree.computeProgress(m_solvedKeys);
    for (int i = 0; i < m_rows.size() && i < progress.size(); ++i) {
        m_rows[i].progress = progress.at(i);
        m_rows[i].displayState = stateForRow(m_rows[i]);
    }
    if (!m_rows.isEmpty())
        emit dataChanged(index(0), index(m_rows.size() - 1),
                         {NodeStateRole, StatusLabelRole, UnlockedRole,
                          OwnDoneRole, OwnTotalRole, ChildDoneRole, ChildTotalRole,
                          LockedTextRole});
}

void TopicGraphModel::expandNode(const QString &id)
{
    const int rowIndex = indexForId(id);
    if (rowIndex < 0)
        return;
    const Row &row = m_rows.at(rowIndex);
    if (row.childIndexes.isEmpty() || !row.visible || m_expanded.contains(id))
        return;
    m_expanded.insert(id);
    recomputeVisibility();
    recomputePositions();
    emit dataChanged(index(0), index(m_rows.size() - 1),
                     {VisibleRole, ExpandedRole, XRole, YRole});
    emit graphChanged();
}

void TopicGraphModel::collapseNode(const QString &id)
{
    if (m_tree.rootId() == id)
        return;
    if (!m_expanded.contains(id))
        return;
    QStringList remove;
    for (const QString &candidate : m_expanded) {
        if (m_tree.isDescendant(id, candidate))
            remove.append(candidate);
    }
    for (const QString &candidate : remove)
        m_expanded.remove(candidate);
    recomputeVisibility();
    recomputePositions();
    emit dataChanged(index(0), index(m_rows.size() - 1),
                     {VisibleRole, ExpandedRole, XRole, YRole});
    emit graphChanged();
}

bool TopicGraphModel::isDescendant(const QString &ancestor, const QString &node) const
{
    return m_tree.isDescendant(ancestor, node);
}

bool TopicGraphModel::isNodeVisible(const QString &id) const
{
    const int index = indexForId(id);
    return index >= 0 && m_rows.at(index).visible;
}

int TopicGraphModel::indexForNode(const QString &id) const
{
    return indexForId(id);
}

void TopicGraphModel::collapseExpandedExceptRoot()
{
    const QString root = m_tree.rootId();
    if (root.isEmpty())
        return;
    QStringList remove;
    for (const QString &candidate : m_expanded) {
        if (candidate != root)
            remove.append(candidate);
    }
    if (remove.isEmpty())
        return;
    for (const QString &candidate : remove)
        m_expanded.remove(candidate);
    recomputeVisibility();
    recomputePositions();
    emit dataChanged(index(0), index(m_rows.size() - 1),
                     {VisibleRole, ExpandedRole, XRole, YRole});
    emit graphChanged();
}

QVariantMap TopicGraphModel::nodeInfo(const QString &id) const
{
    QVariantMap result;
    const int index = indexForId(id);
    if (index < 0)
        return result;
    const Row &row = m_rows.at(index);
    result.insert(QStringLiteral("id"), row.node.id);
    result.insert(QStringLiteral("name"), row.node.name);
    result.insert(QStringLiteral("description"), row.node.description);
    result.insert(QStringLiteral("state"), row.displayState);
    result.insert(QStringLiteral("statusLabel"), statusLabel(row.displayState));
    result.insert(QStringLiteral("unlocked"), row.progress.unlocked);
    result.insert(QStringLiteral("hasChildren"), !row.childIndexes.isEmpty());
    result.insert(QStringLiteral("ownDone"), row.progress.ownDone);
    result.insert(QStringLiteral("ownTotal"), row.progress.ownTotal);
    if (m_fixtureMode) {
        if (row.node.metadata.contains(QStringLiteral("fixtureDone")))
            result.insert(QStringLiteral("ownDone"),
                          row.node.metadata.value(QStringLiteral("fixtureDone")).toInt());
        if (row.node.metadata.contains(QStringLiteral("fixtureTotal")))
            result.insert(QStringLiteral("ownTotal"),
                          row.node.metadata.value(QStringLiteral("fixtureTotal")).toInt());
    }
    result.insert(QStringLiteral("childDone"), row.progress.childDone);
    result.insert(QStringLiteral("childTotal"), row.progress.childTotal);
    result.insert(QStringLiteral("lockedText"), row.progress.unlocked ? QString()
                 : QStringLiteral("完成全部子知识点后解锁"));
    result.insert(QStringLiteral("problems"),
                  problemList(row.node, row.progress.unlocked));
    return result;
}

QVariantList TopicGraphModel::problemsForNode(const QString &id) const
{
    const int index = indexForId(id);
    if (index < 0)
        return {};
    const Row &row = m_rows.at(index);
    return problemList(row.node, row.progress.unlocked);
}

QVariantList TopicGraphModel::problemList(const TopicNode &node, bool unlocked) const
{
    QVariantList result;
    if (!unlocked)
        return result;
    for (const TopicProblem &problem : node.problems) {
        QVariantMap item;
        item.insert(QStringLiteral("oj"), problem.oj);
        item.insert(QStringLiteral("problemId"), problem.problemId);
        item.insert(QStringLiteral("problem_id"), problem.problemId);
        item.insert(QStringLiteral("title"), problem.title);
        bool complete = m_solvedKeys.contains(TopicTree::problemKey(problem.oj,
                                                                    problem.problemId));
        if (m_fixtureMode) {
            const int index = indexForId(node.id);
            if (index >= 0 && m_rows.at(index).displayState
                    == QStringLiteral("completed"))
                complete = true;
        }
        item.insert(QStringLiteral("completed"), complete);
        result.append(item);
    }
    return result;
}

QString TopicGraphModel::stateForRow(const Row &row) const
{
    if (m_fixtureMode) {
        const QString fixture = row.node.metadata.value(
            QStringLiteral("fixtureState")).toString();
        if (!fixture.isEmpty())
            return fixture;
    }
    return row.progress.state;
}

QString TopicGraphModel::statusLabel(const QString &state) const
{
    if (state == QStringLiteral("completed"))
        return QStringLiteral("已完成");
    if (state == QStringLiteral("in_progress"))
        return QStringLiteral("进行中");
    if (state == QStringLiteral("locked"))
        return QStringLiteral("未解锁");
    return QStringLiteral("可开始");
}

int TopicGraphModel::indexForId(const QString &id) const
{
    return m_indexById.value(id, -1);
}

void TopicGraphModel::notifyAllChanged()
{
    if (m_rows.isEmpty())
        return;
    emit dataChanged(index(0), index(m_rows.size() - 1));
    emit graphChanged();
}
