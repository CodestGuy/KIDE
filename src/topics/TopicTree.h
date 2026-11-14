#pragma once

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

struct TopicProblem
{
    QString oj;
    QString problemId;
    QString title;
    int sortOrder = 0;
};

struct TopicNode
{
    QString id;
    QString parentId;
    QString name;
    QString description;
    int sortOrder = 0;
    QJsonObject metadata;
    QVector<TopicProblem> problems;
};

struct TopicProgress
{
    int ownDone = 0;
    int ownTotal = 0;
    int childDone = 0;
    int childTotal = 0;
    bool hasChildren = false;
    bool childrenComplete = true;
    bool unlocked = true;
    bool complete = false;
    QString state; // locked | available | in_progress | completed
};

// Parsed, validated topic tree.  The model is deliberately independent from
// the QML graph and from the network/cache layer.
class TopicTree
{
public:
    bool load(const QByteArray &data, QString *error = nullptr);
    bool loadFromObject(const QJsonObject &envelope, QString *error = nullptr);

    bool isValid() const { return m_valid; }
    QString id() const { return m_id; }
    QString name() const { return m_name; }
    QString rootId() const { return m_rootId; }
    int schemaVersion() const { return m_schemaVersion; }
    qint64 treeVersion() const { return m_treeVersion; }
    QString contentHash() const { return m_contentHash; }
    QDateTime updatedAt() const { return m_updatedAt; }
    QString scope() const { return m_scope; }
    QString ownerId() const { return m_ownerId; }

    const QHash<QString, TopicNode> &nodes() const { return m_nodes; }
    const QHash<QString, QStringList> &children() const { return m_children; }
    QStringList preorder() const;
    int depthOf(const QString &id) const;
    bool isDescendant(const QString &ancestor, const QString &node) const;
    QVector<TopicProgress> computeProgress(const QSet<QString> &solvedKeys) const;

    static QString problemKey(const QString &oj, const QString &problemId);

private:
    bool parseNode(const QJsonObject &object, const QString &parentId,
                   int depth, QSet<QString> *seen, QString *error);
    void sortChildren();

    bool m_valid = false;
    QString m_id;
    QString m_name;
    QString m_rootId;
    int m_schemaVersion = 1;
    qint64 m_treeVersion = 0;
    QString m_contentHash;
    QDateTime m_updatedAt;
    QString m_scope = QStringLiteral("system");
    QString m_ownerId;
    QHash<QString, TopicNode> m_nodes;
    QHash<QString, QStringList> m_children;
};
