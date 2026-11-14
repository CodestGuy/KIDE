#include "topics/TopicTree.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QMap>
#include <algorithm>
#include <functional>

namespace {
QString normalizedOJ(const QString &value)
{
    return value.trimmed().toLower();
}

QString normalizedProblemId(const QString &value)
{
    return value.trimmed();
}

int integerValue(const QJsonObject &object, const char *camel, const char *snake,
                 int fallback = 0)
{
    if (object.contains(QLatin1String(camel)))
        return object.value(QLatin1String(camel)).toInt(fallback);
    return object.value(QLatin1String(snake)).toInt(fallback);
}

QString stringValue(const QJsonObject &object, const char *camel, const char *snake)
{
    if (object.contains(QLatin1String(camel)))
        return object.value(QLatin1String(camel)).toString();
    return object.value(QLatin1String(snake)).toString();
}

void setError(QString *error, const QString &message)
{
    if (error)
        *error = message;
}
} // namespace

QString TopicTree::problemKey(const QString &oj, const QString &problemId)
{
    return normalizedOJ(oj) + QLatin1Char(':') + normalizedProblemId(problemId);
}

bool TopicTree::load(const QByteArray &data, QString *error)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setError(error, QStringLiteral("题单数据不是有效 JSON 对象"));
        return false;
    }
    return loadFromObject(document.object(), error);
}

bool TopicTree::loadFromObject(const QJsonObject &envelope, QString *error)
{
    if (error)
        error->clear();
    m_valid = false;
    m_nodes.clear();
    m_children.clear();

    QJsonObject treeObject = envelope.value(QStringLiteral("tree")).toObject();
    if (treeObject.isEmpty() && envelope.value(QStringLiteral("root")).isObject())
        treeObject = envelope;
    if (treeObject.isEmpty()) {
        setError(error, QStringLiteral("题单缺少 tree 对象"));
        return false;
    }

    m_schemaVersion = envelope.value(QStringLiteral("schemaVersion")).toInt(
        treeObject.value(QStringLiteral("schemaVersion")).toInt(1));
    m_treeVersion = envelope.value(QStringLiteral("treeVersion")).toVariant().toLongLong();
    if (m_treeVersion <= 0)
        m_treeVersion = treeObject.value(QStringLiteral("treeVersion")).toVariant().toLongLong();
    m_contentHash = envelope.value(QStringLiteral("contentHash")).toString(
        treeObject.value(QStringLiteral("contentHash")).toString());
    m_updatedAt = QDateTime::fromString(
        envelope.value(QStringLiteral("updatedAt")).toString(),
        Qt::ISODateWithMs);
    m_scope = envelope.value(QStringLiteral("scope")).toString(
        treeObject.value(QStringLiteral("scope")).toString(QStringLiteral("system")));
    m_ownerId = envelope.value(QStringLiteral("ownerId")).toString(
        treeObject.value(QStringLiteral("ownerId")).toString());

    m_id = treeObject.value(QStringLiteral("id")).toString();
    m_name = treeObject.value(QStringLiteral("name")).toString();
    const QJsonObject root = treeObject.value(QStringLiteral("root")).toObject();
    if (m_id.isEmpty())
        m_id = root.value(QStringLiteral("id")).toString();
    if (m_name.isEmpty())
        m_name = root.value(QStringLiteral("name")).toString(m_id);
    const QString rootId = root.value(QStringLiteral("id")).toString(m_id);
    if (root.isEmpty() || rootId.isEmpty()) {
        setError(error, QStringLiteral("题单缺少根节点或 ID"));
        return false;
    }

    QSet<QString> seen;
    m_rootId = rootId;
    if (!parseNode(root, QString(), 0, &seen, error))
        return false;

    m_treeVersion = std::max<qint64>(1, m_treeVersion);
    if (m_contentHash.isEmpty())
        m_contentHash = QStringLiteral("local-%1").arg(m_treeVersion);
    sortChildren();

    // Verify every parsed node is reachable from the root.  This also catches
    // malformed duplicate/closed structures before they reach QML.
    QSet<QString> reachable;
    std::function<void(const QString &)> walk = [&](const QString &id) {
        if (reachable.contains(id))
            return;
        reachable.insert(id);
        for (const QString &child : m_children.value(id))
            walk(child);
    };
    walk(m_rootId);
    if (reachable.size() != m_nodes.size()) {
        setError(error, QStringLiteral("题单存在不可达节点"));
        return false;
    }

    m_valid = true;
    if (error)
        error->clear();
    return true;
}

bool TopicTree::parseNode(const QJsonObject &object, const QString &parentId,
                          int depth, QSet<QString> *seen, QString *error)
{
    if (depth > 64) {
        setError(error, QStringLiteral("题单层级超过 64"));
        return false;
    }
    const QString id = object.value(QStringLiteral("id")).toString().trimmed();
    if (id.isEmpty()) {
        setError(error, QStringLiteral("题单存在空节点 ID"));
        return false;
    }
    if (seen->contains(id)) {
        setError(error, QStringLiteral("题单存在重复节点 ID：%1").arg(id));
        return false;
    }
    seen->insert(id);

    TopicNode node;
    node.id = id;
    node.parentId = parentId;
    node.name = object.value(QStringLiteral("name")).toString(id);
    node.description = object.value(QStringLiteral("description")).toString();
    node.sortOrder = integerValue(object, "sortOrder", "sort_order");
    node.metadata = object.value(QStringLiteral("metadata")).toObject();
    const QJsonArray problems = object.value(QStringLiteral("problems")).toArray();
    for (int i = 0; i < problems.size(); ++i) {
        const QJsonObject problemObject = problems.at(i).toObject();
        TopicProblem problem;
        problem.oj = normalizedOJ(stringValue(problemObject, "oj", "oj_code"));
        problem.problemId = normalizedProblemId(
            stringValue(problemObject, "problemId", "problem_id"));
        problem.title = problemObject.value(QStringLiteral("title")).toString();
        problem.sortOrder = integerValue(problemObject, "sortOrder", "sort_order", i);
        if (problem.oj.isEmpty() || problem.problemId.isEmpty()) {
            setError(error, QStringLiteral("节点 %1 存在无效题目").arg(id));
            return false;
        }
        bool duplicate = false;
        for (const TopicProblem &existing : node.problems) {
            if (problemKey(existing.oj, existing.problemId)
                    == problemKey(problem.oj, problem.problemId)) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            setError(error, QStringLiteral("节点 %1 存在重复题目").arg(id));
            return false;
        }
        node.problems.append(problem);
    }
    std::sort(node.problems.begin(), node.problems.end(),
              [](const TopicProblem &a, const TopicProblem &b) {
        if (a.sortOrder != b.sortOrder)
            return a.sortOrder < b.sortOrder;
        if (a.oj != b.oj)
            return a.oj < b.oj;
        return a.problemId < b.problemId;
    });

    const QStringList children = [&]() {
        QStringList result;
        const QJsonArray array = object.value(QStringLiteral("children")).toArray();
        for (int i = 0; i < array.size(); ++i) {
            const QJsonObject child = array.at(i).toObject();
            const QString childId = child.value(QStringLiteral("id")).toString();
            if (!parseNode(child, id, depth + 1, seen, error))
                return QStringList();
            result.append(childId);
        }
        return result;
    }();
    if (error && !error->isEmpty())
        return false;

    m_nodes.insert(id, node);
    m_children.insert(id, children);
    return true;
}

void TopicTree::sortChildren()
{
    for (auto it = m_children.begin(); it != m_children.end(); ++it) {
        QStringList list = it.value();
        std::sort(list.begin(), list.end(), [this](const QString &a, const QString &b) {
            const TopicNode left = m_nodes.value(a);
            const TopicNode right = m_nodes.value(b);
            if (left.sortOrder != right.sortOrder)
                return left.sortOrder < right.sortOrder;
            return left.name.localeAwareCompare(right.name) < 0;
        });
        it.value() = list;
    }
}

QStringList TopicTree::preorder() const
{
    QStringList result;
    if (!m_nodes.contains(m_rootId))
        return result;
    std::function<void(const QString &)> walk = [&](const QString &id) {
        result.append(id);
        for (const QString &child : m_children.value(id))
            walk(child);
    };
    walk(m_rootId);
    return result;
}

int TopicTree::depthOf(const QString &id) const
{
    int depth = 0;
    QString current = id;
    while (m_nodes.contains(current) && !m_nodes.value(current).parentId.isEmpty()) {
        current = m_nodes.value(current).parentId;
        ++depth;
        if (depth > 128)
            break;
    }
    return depth;
}

bool TopicTree::isDescendant(const QString &ancestor, const QString &node) const
{
    QString current = node;
    while (m_nodes.contains(current)) {
        if (current == ancestor)
            return true;
        current = m_nodes.value(current).parentId;
    }
    return false;
}

QVector<TopicProgress> TopicTree::computeProgress(const QSet<QString> &solvedKeys) const
{
    QHash<QString, TopicProgress> memo;
    std::function<TopicProgress(const QString &)> compute = [&](const QString &id) {
        if (memo.contains(id))
            return memo.value(id);
        const TopicNode node = m_nodes.value(id);
        TopicProgress progress;
        progress.hasChildren = !m_children.value(id).isEmpty();
        progress.ownTotal = node.problems.size();
        for (const TopicProblem &problem : node.problems) {
            if (solvedKeys.contains(problemKey(problem.oj, problem.problemId)))
                ++progress.ownDone;
        }
        progress.childrenComplete = true;
        for (const QString &childId : m_children.value(id)) {
            const TopicProgress child = compute(childId);
            // Parent progress reflects the entire descendant tree, not only
            // the direct child's own questions.
            progress.childDone += child.ownDone + child.childDone;
            progress.childTotal += child.ownTotal + child.childTotal;
            if (!child.complete)
                progress.childrenComplete = false;
        }
        // The full curriculum is freely explorable.  A parent still aggregates
        // completion for its colour, but it never hides its own questions or
        // blocks navigation to a child.
        progress.unlocked = true;
        progress.complete = progress.childrenComplete
            && (progress.ownTotal == 0 || progress.ownDone == progress.ownTotal);
        if (progress.complete)
            progress.state = QStringLiteral("completed");
        else if (progress.ownDone > 0 || progress.childDone > 0)
            progress.state = QStringLiteral("in_progress");
        else
            progress.state = QStringLiteral("available");
        memo.insert(id, progress);
        return progress;
    };

    QVector<TopicProgress> result;
    const QStringList order = preorder();
    result.reserve(order.size());
    for (const QString &id : order)
        result.append(compute(id));
    return result;
}
