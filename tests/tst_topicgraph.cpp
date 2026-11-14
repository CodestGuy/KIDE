#include "topics/TopicGraphModel.h"
#include "topics/TopicTree.h"

#include <QAbstractItemModel>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QTest>

namespace {
QByteArray baseTree()
{
    return R"JSON({
      "schemaVersion": 1,
      "treeVersion": 3,
      "contentHash": "unit-hash",
      "updatedAt": "2026-11-14T00:00:00Z",
      "tree": {
        "id": "csp-j",
        "name": "CSP-J",
        "root": {
          "id": "csp-j",
          "name": "CSP-J",
          "sortOrder": 0,
          "problems": [{"oj":"luogu","problemId":"P1001","sortOrder":0}],
          "children": [
            {"id":"graph","name":"图论","sortOrder":0,
             "problems":[{"oj":"luogu","problemId":"P1002","sortOrder":0}],"children":[]},
            {"id":"dp","name":"动态规划","sortOrder":1,
             "problems":[{"oj":"luogu","problemId":"P1003","sortOrder":0}],"children":[]},
            {"id":"search","name":"搜索","sortOrder":2,
             "problems":[{"oj":"luogu","problemId":"P1004","sortOrder":0}],"children":[]},
            {"id":"ds","name":"数据结构","sortOrder":3,
             "problems":[{"oj":"luogu","problemId":"P1005","sortOrder":0}],"children":[]},
            {"id":"math","name":"数学","sortOrder":4,
             "problems":[{"oj":"luogu","problemId":"P1006","sortOrder":0}],"children":[]},
            {"id":"ideas","name":"基础算法思想","sortOrder":5,
             "problems":[{"oj":"luogu","problemId":"P1007","sortOrder":0}],"children":[]}
          ]
        }
      }
    })JSON";
}

QByteArray multiLevelTree()
{
    return R"JSON({
      "schemaVersion": 1,
      "treeVersion": 4,
      "contentHash": "multi",
      "tree": {
        "id": "csp-j",
        "name": "CSP-J",
        "root": {
          "id": "csp-j",
          "name": "CSP-J",
          "problems": [],
          "children": [
            {"id":"dp","name":"动态规划","sortOrder":0,"problems":[],
             "children":[
               {"id":"knapsack","name":"背包 DP","sortOrder":0,"problems":[],
                "children":[
                  {"id":"01","name":"01 背包","sortOrder":0,"problems":[],"children":[]}
                ]}
             ]}
          ]
        }
      }
    })JSON";
}

QByteArray branchTree()
{
    return R"JSON({
      "schemaVersion": 1,
      "treeVersion": 5,
      "contentHash": "branches",
      "tree": {
        "id": "csp-j",
        "name": "CSP-J",
        "root": {
          "id": "csp-j",
          "name": "CSP-J",
          "problems": [],
          "children": [
            {"id":"left","name":"Left","sortOrder":0,"problems":[],
             "children":[
               {"id":"left-child","name":"Left Child","sortOrder":0,
                "problems":[],"children":[]}
             ]},
            {"id":"right","name":"Right","sortOrder":1,"problems":[],
             "children":[
               {"id":"right-child","name":"Right Child","sortOrder":0,
                "problems":[],"children":[]}
             ]}
          ]
        }
      }
    })JSON";
}

QVariantList solved(const QStringList &ids)
{
    QVariantList result;
    for (const QString &id : ids) {
        QVariantMap item;
        item.insert(QStringLiteral("oj"), QStringLiteral("luogu"));
        item.insert(QStringLiteral("problem_id"), id);
        result.append(item);
    }
    return result;
}

QStringList sixLeafIds()
{
    return {QStringLiteral("P1002"), QStringLiteral("P1003"),
            QStringLiteral("P1004"), QStringLiteral("P1005"),
            QStringLiteral("P1006"), QStringLiteral("P1007")};
}
} // namespace

class TestTopicGraph : public QObject
{
    Q_OBJECT

private slots:
    void parsesAndComputesUnlockRules()
    {
        TopicTree tree;
        QString error;
        QVERIFY2(tree.load(baseTree(), &error), qPrintable(error));
        QCOMPARE(tree.preorder().size(), 7);
        QCOMPARE(tree.rootId(), QStringLiteral("csp-j"));
        QCOMPARE(tree.treeVersion(), 3);

        QSet<QString> solvedKeys;
        QVector<TopicProgress> progress = tree.computeProgress(solvedKeys);
        QCOMPARE(progress.size(), 7);
        QCOMPARE(progress[0].state, QStringLiteral("available"));
        QVERIFY(progress[0].unlocked);
        for (int i = 1; i < progress.size(); ++i) {
            QCOMPARE(progress[i].state, QStringLiteral("available"));
            QVERIFY(progress[i].unlocked);
        }

        // Five of six leaves: root is partial, the leaf is complete.
        for (int i = 0; i < 5; ++i)
            solvedKeys.insert(TopicTree::problemKey("luogu", sixLeafIds()[i]));
        progress = tree.computeProgress(solvedKeys);
        QCOMPARE(progress[0].state, QStringLiteral("in_progress"));
        QCOMPARE(progress[0].childDone, 5);
        QCOMPARE(progress[1].state, QStringLiteral("completed"));

        // All leaves: the root has all descendants, but not its own question.
        for (int i = 5; i < 6; ++i)
            solvedKeys.insert(TopicTree::problemKey("luogu", sixLeafIds()[i]));
        progress = tree.computeProgress(solvedKeys);
        QVERIFY(progress[0].unlocked);
        QCOMPARE(progress[0].state, QStringLiteral("in_progress"));
        QCOMPARE(progress[0].ownDone, 0);
        QCOMPARE(progress[0].ownTotal, 1);
        QCOMPARE(progress[0].childDone, 6);

        solvedKeys.insert(TopicTree::problemKey("luogu", "P1001"));
        progress = tree.computeProgress(solvedKeys);
        QCOMPARE(progress[0].state, QStringLiteral("completed"));
        QVERIFY(progress[0].complete);
    }

    void graphVisibilityAndProblemGating()
    {
        TopicTree tree;
        QVERIFY(tree.load(baseTree()));
        TopicGraphModel model;
        model.setViewport(1280, 800);
        model.applyTree(tree);
        QCOMPARE(model.rowCount(), 7);
        QCOMPARE(model.edges().size(), 6);

        int visible = 0;
        for (int i = 0; i < model.rowCount(); ++i) {
            if (model.data(model.index(i), TopicGraphModel::VisibleRole).toBool())
                ++visible;
        }
        QCOMPARE(visible, 7);
        // The full curriculum is freely explorable: direct questions are
        // visible before all children are complete.
        QCOMPARE(model.problemsForNode(QStringLiteral("csp-j")).size(), 1);
        QCOMPARE(model.problemsForNode(QStringLiteral("graph")).size(), 1);

        const QVariantList leafSolved = solved(
            {QStringLiteral("P1002"), QStringLiteral("P1003"),
             QStringLiteral("P1004"), QStringLiteral("P1005"),
             QStringLiteral("P1006"), QStringLiteral("P1007")});
        model.setSolvedProblems(leafSolved);
        QCOMPARE(model.problemsForNode(QStringLiteral("csp-j")).size(), 1);
        QCOMPARE(model.data(model.index(0), TopicGraphModel::NodeStateRole).toString(),
                 QStringLiteral("in_progress"));
        QCOMPARE(model.data(model.index(0), TopicGraphModel::ChildDoneRole).toInt(), 6);

        QVariantList allSolved = leafSolved;
        QVariantMap rootProblem;
        rootProblem.insert(QStringLiteral("oj"), QStringLiteral("luogu"));
        rootProblem.insert(QStringLiteral("problem_id"), QStringLiteral("P1001"));
        allSolved.append(rootProblem);
        model.setSolvedProblems(allSolved);
        QCOMPARE(model.data(model.index(0), TopicGraphModel::NodeStateRole).toString(),
                 QStringLiteral("completed"));
    }

    void multiLevelExpansionAndCollapse()
    {
        TopicTree tree;
        QVERIFY(tree.load(multiLevelTree()));
        TopicGraphModel model;
        model.setViewport(1280, 800);
        model.applyTree(tree);
        QCOMPARE(model.rowCount(), 4);
        QVERIFY(model.isNodeVisible(QStringLiteral("csp-j")));
        QVERIFY(model.isNodeVisible(QStringLiteral("dp")));
        QVERIFY(!model.isNodeVisible(QStringLiteral("knapsack")));

        model.expandNode(QStringLiteral("dp"));
        QVERIFY(model.isNodeVisible(QStringLiteral("knapsack")));
        QVERIFY(!model.isNodeVisible(QStringLiteral("01")));
        model.expandNode(QStringLiteral("knapsack"));
        QVERIFY(model.isNodeVisible(QStringLiteral("01")));
        QVERIFY(model.isDescendant(QStringLiteral("dp"), QStringLiteral("01")));

        model.collapseNode(QStringLiteral("dp"));
        QVERIFY(!model.isNodeVisible(QStringLiteral("knapsack")));
        QVERIFY(!model.isNodeVisible(QStringLiteral("01")));

        model.expandNode(QStringLiteral("dp"));
        model.expandNode(QStringLiteral("knapsack"));
        model.collapseExpandedExceptRoot();
        QVERIFY(model.isNodeVisible(QStringLiteral("dp")));
        QVERIFY(!model.isNodeVisible(QStringLiteral("knapsack")));
    }

    void importEligibilityAndSubtreeProblems()
    {
        TopicTree tree;
        QVERIFY(tree.load(baseTree()));
        TopicGraphModel model;
        model.setViewport(1280, 800);
        model.applyTree(tree);

        // Root has unfinished children; its own question is irrelevant to the
        // import gate.  A leaf with questions is importable without requiring
        // its own completion first.
        QVERIFY(!model.canImportNode(QStringLiteral("csp-j")));
        QVERIFY(model.canImportNode(QStringLiteral("graph")));
        QCOMPARE(model.problemsForSubtree(QStringLiteral("csp-j")).size(), 7);
        QCOMPARE(model.problemsForSubtree(QStringLiteral("graph")).first()
                     .toMap().value(QStringLiteral("problemId")).toString(),
                 QStringLiteral("P1002"));

        QVariantList childSolved;
        for (const QString &problem : sixLeafIds())
            childSolved.append(solved({problem}).first());
        model.setSolvedProblems(childSolved);
        QCOMPARE(model.data(model.index(0), TopicGraphModel::NodeStateRole).toString(),
                 QStringLiteral("in_progress"));
        QVERIFY(model.canImportNode(QStringLiteral("csp-j")));
        QCOMPARE(model.problemsForSubtree(QStringLiteral("csp-j")).size(), 7);

        TopicTree emptyTree;
        QVERIFY(emptyTree.load(multiLevelTree()));
        TopicGraphModel emptyModel;
        emptyModel.applyTree(emptyTree);
        QVERIFY(!emptyModel.canImportNode(QStringLiteral("01")));
    }

    void branchSwitchCollapsesUnrelatedExpansion()
    {
        TopicTree tree;
        QVERIFY(tree.load(branchTree()));
        TopicGraphModel model;
        model.setViewport(1280, 800);
        model.applyTree(tree);
        model.expandNode(QStringLiteral("left"));
        model.expandNode(QStringLiteral("left-child"));
        QVERIFY(model.isNodeVisible(QStringLiteral("left-child")));

        // Moving to the other subtree must remove the left branch that was
        // revealed by the previous hover.
        model.collapseToPath(QStringLiteral("right"));
        QVERIFY(!model.isNodeVisible(QStringLiteral("left-child")));
        QVERIFY(model.isNodeVisible(QStringLiteral("right")));
        model.expandNode(QStringLiteral("right"));
        QVERIFY(model.isNodeVisible(QStringLiteral("right-child")));

        // Moving into a descendant keeps the ancestor path.
        model.collapseToPath(QStringLiteral("left"));
        model.expandNode(QStringLiteral("left"));
        model.expandNode(QStringLiteral("left-child"));
        model.collapseToPath(QStringLiteral("left-child"));
        QVERIFY(model.isNodeVisible(QStringLiteral("left-child")));
        QVERIFY(!model.isNodeVisible(QStringLiteral("right-child")));
    }

    void solvedProgressReplacementDoesNotLeakAccounts()
    {
        TopicTree tree;
        QVERIFY(tree.load(baseTree()));
        TopicGraphModel model;
        model.applyTree(tree);

        model.setSolvedProblems(solved({QStringLiteral("P1002")}));
        QCOMPARE(model.data(model.index(1), TopicGraphModel::NodeStateRole).toString(),
                 QStringLiteral("completed"));

        // Simulates a different account's empty solved repository replacing
        // the former account's list.  No old completion may remain visible.
        model.setSolvedProblems({});
        QCOMPARE(model.data(model.index(1), TopicGraphModel::NodeStateRole).toString(),
                 QStringLiteral("available"));
        QCOMPARE(model.data(model.index(0), TopicGraphModel::NodeStateRole).toString(),
                 QStringLiteral("available"));

        model.setSolvedProblems(solved({QStringLiteral("P1003")}));
        QCOMPARE(model.data(model.index(1), TopicGraphModel::NodeStateRole).toString(),
                 QStringLiteral("available"));
        QCOMPARE(model.data(model.index(2), TopicGraphModel::NodeStateRole).toString(),
                 QStringLiteral("completed"));
    }

    void fullCspJCurriculumKeepsAllAssociations()
    {
        QFile file(QStringLiteral(":/topics/csp-j.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        TopicTree tree;
        QString error;
        QVERIFY2(tree.load(file.readAll(), &error), qPrintable(error));
        QCOMPARE(tree.rootId(), QStringLiteral("csp-j"));
        QCOMPARE(tree.preorder().size(), 98);
        QCOMPARE(tree.children().value(QStringLiteral("csp-j")).size(), 8);
        QCOMPARE(tree.nodes().value(QStringLiteral("csp-j")).problems.size(), 16);

        QHash<QString, int> occurrences;
        int links = 0;
        for (const QString &id : tree.preorder()) {
            const TopicNode node = tree.nodes().value(id);
            QVERIFY(!node.name.isEmpty());
            for (const TopicProblem &problem : node.problems) {
                QVERIFY(!problem.title.isEmpty());
                ++links;
                occurrences[problem.problemId] += 1;
            }
        }
        QCOMPARE(links, 714);
        QCOMPARE(occurrences.size(), 515);
        QCOMPARE(occurrences.value(QStringLiteral("P1059")), 5);
        QCOMPARE(occurrences.value(QStringLiteral("P1157")), 5);
        QVERIFY(occurrences.value(QStringLiteral("P5660")) >= 2);

        TopicGraphModel model;
        model.setViewport(1280, 800);
        model.applyTree(tree);
        const QVariantMap rootInfo = model.nodeInfo(QStringLiteral("csp-j"));
        QCOMPARE(rootInfo.value(QStringLiteral("childCount")).toInt(), 8);
        QCOMPARE(rootInfo.value(QStringLiteral("aggregateTotal")).toInt(), 714);
        QCOMPARE(rootInfo.value(QStringLiteral("pathText")).toString(),
                 QStringLiteral("CSP-J"));
        const QVariantList children = model.childrenForNode(QStringLiteral("csp-j"));
        QCOMPARE(children.size(), 8);
        QCOMPARE(children.first().toMap().value(QStringLiteral("name")).toString(),
                 QStringLiteral("C++ 程序设计"));
        QCOMPARE(children.first().toMap().value(QStringLiteral("problems")).toList().size(),
                 5);
    }

    void rejectsInvalidTrees()
    {
        QJsonObject root;
        root.insert(QStringLiteral("id"), QStringLiteral("root"));
        root.insert(QStringLiteral("name"), QStringLiteral("Root"));
        QJsonArray children;
        QJsonObject duplicate;
        duplicate.insert(QStringLiteral("id"), QStringLiteral("root"));
        duplicate.insert(QStringLiteral("name"), QStringLiteral("Duplicate"));
        children.append(duplicate);
        root.insert(QStringLiteral("children"), children);
        QJsonObject treeObject;
        treeObject.insert(QStringLiteral("id"), QStringLiteral("root"));
        treeObject.insert(QStringLiteral("name"), QStringLiteral("Root"));
        treeObject.insert(QStringLiteral("root"), root);
        QJsonObject envelope;
        envelope.insert(QStringLiteral("tree"), treeObject);
        TopicTree tree;
        QString error;
        QVERIFY(!tree.load(QJsonDocument(envelope).toJson(), &error));
        QVERIFY(!error.isEmpty());
    }
};

QTEST_MAIN(TestTopicGraph)
#include "tst_topicgraph.moc"
