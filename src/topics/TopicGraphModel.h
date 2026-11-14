#pragma once

#include "topics/TopicTree.h"

#include <QAbstractListModel>
#include <QSet>
#include <QVariantList>
#include <QVariantMap>

class TopicGraphModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QVariantList edges READ edges NOTIFY graphChanged)
    Q_PROPERTY(int count READ count NOTIFY graphChanged)
    Q_PROPERTY(QString sheetName READ sheetName NOTIFY graphChanged)
    Q_PROPERTY(QString rootId READ rootId NOTIFY graphChanged)
    Q_PROPERTY(bool fixtureMode READ fixtureMode WRITE setFixtureMode
               NOTIFY fixtureModeChanged)

public:
    enum Roles {
        NodeIdRole = Qt::UserRole + 1,
        ParentIdRole,
        NameRole,
        DescriptionRole,
        NodeStateRole,
        StatusLabelRole,
        UnlockedRole,
        VisibleRole,
        ExpandedRole,
        HasChildrenRole,
        IsRootRole,
        DepthRole,
        XRole,
        YRole,
        RadiusRole,
        OwnDoneRole,
        OwnTotalRole,
        ChildDoneRole,
        ChildTotalRole,
        AggregateDoneRole,
        AggregateTotalRole,
        ChildCountRole,
        SiblingIndexRole,
        SiblingCountRole,
        CanImportRole,
        SubtreeProblemCountRole,
        PathTextRole,
        ProblemCountRole,
        NodeIndexRole,
        ParentIndexRole,
        LockedTextRole,
    };
    Q_ENUM(Roles)

    explicit TopicGraphModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_rows.size(); }
    QString sheetName() const { return m_tree.name(); }
    QString rootId() const { return m_tree.rootId(); }
    QVariantList edges() const;
    bool fixtureMode() const { return m_fixtureMode; }
    void setFixtureMode(bool enabled);

    void applyTree(const TopicTree &tree);
    void clear();
    void setSolvedProblems(const QVariantList &problems);
    Q_INVOKABLE void setViewport(qreal width, qreal height);

    Q_INVOKABLE void expandNode(const QString &id);
    Q_INVOKABLE void collapseNode(const QString &id);
    Q_INVOKABLE void collapseExpandedExceptRoot();
    Q_INVOKABLE void collapseToPath(const QString &id);
    Q_INVOKABLE void setFocusNode(const QString &id);
    Q_INVOKABLE bool isDescendant(const QString &ancestor, const QString &node) const;
    Q_INVOKABLE bool isNodeVisible(const QString &id) const;
    Q_INVOKABLE int indexForNode(const QString &id) const;
    Q_INVOKABLE QVariantMap nodeInfo(const QString &id) const;
    Q_INVOKABLE QVariantList problemsForNode(const QString &id) const;
    Q_INVOKABLE QVariantList problemsForSubtree(const QString &id) const;
    Q_INVOKABLE bool canImportNode(const QString &id) const;
    Q_INVOKABLE QVariantList childrenForNode(const QString &id) const;
    Q_INVOKABLE QVariantList pathForNode(const QString &id) const;
    Q_INVOKABLE QVariantList visibleBounds() const;

signals:
    void graphChanged();
    void fixtureModeChanged();

private:
    struct Row {
        TopicNode node;
        TopicProgress progress;
        QString displayState;
        int depth = 0;
        int parentIndex = -1;
        int siblingIndex = 0;
        int siblingCount = 0;
        QVector<int> childIndexes;
        qreal x = 0;
        qreal y = 0;
        qreal radius = 32;
        qreal angle = 0;
        qreal distance = 0;
        bool visible = false;
        bool expanded = false;
    };

    void rebuildRows();
    void recomputeVisibility();
    void recomputePositions();
    void resolveCollisions();
    void refreshVisibleData();
    QString stateForRow(const Row &row) const;
    QString statusLabel(const QString &state) const;
    int indexForId(const QString &id) const;
    QVariantList problemList(const TopicNode &node, bool unlocked = true) const;
    QVariantList subtreeProblemList(const QString &id) const;
    QVariantMap childInfo(const Row &row) const;
    QString pathText(const QString &id) const;
    bool rowInFocus(const Row &row) const;
    void notifyAllChanged();

    TopicTree m_tree;
    QVector<Row> m_rows;
    QHash<QString, int> m_indexById;
    QSet<QString> m_expanded;
    QSet<QString> m_solvedKeys;
    QString m_focusId;
    bool m_fixtureMode = false;
    qreal m_viewportWidth = 1280;
    qreal m_viewportHeight = 720;
};
