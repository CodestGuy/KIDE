# 巅峰之路题单导入与 IDE 侧边题单栏

## 导入条件

`TopicGraphModel::canImportNode()` 使用当前真实学习进度：

- 节点必须有直属或后代题目；
- 有子知识点时，全部直接子节点必须为 `completed`（绿色）；由于父节点完成状态递归汇总后代，绿色子节点保证整个子树完成；
- 没有子知识点时，只要自身关联题目即可导入，不额外要求叶子自身已完成；
- 自己是否绿色不参与父节点判断；
- 没有子节点且没有题目的节点不能导入。

实现：

```text
qml/components/pinnacle/PinnacleRoadPage.qml
src/topics/TopicGraphModel.cpp
```

## 双击导入

节点 `MouseArea` 同时处理：

- `onClicked`：保留原有单击选中/固定/详情行为；
- `onDoubleClicked`：检查 `canImport`，符合条件时发出 `problemsImported`。

`clickedNode()` 对同一节点的第二次 click 在 450ms 内不重复执行，避免一次双击产生两次选中。不可导入的节点双击不导入、不关闭页面、不显示 Toast/提示/禁用文案。

导入数据来自节点的子树，按原始先序顺序：

1. 当前节点直属题目；
2. 依次遍历子节点；
3. 同一 `(oj, problemId)` 只保留第一次出现，避免侧边栏出现重复行；
4. 不重新按题号排序。

导入后：

- 关闭巅峰之路；
- 自动设置活动题单；
- 侧边栏展开；
- **不自动打开第一题**；
- 编辑器内容、文件、光标、选区、撤销历史均不被触碰。

## IDE 侧边栏

新增 `qml/components/ProblemSidebar.qml`，位于 `Main.qml` 的 workspace `RowLayout` 最左侧。

- 没有导入题单时：`visible=false` 且宽度 0，不显示任何空栏、占位或切换按钮。
- 成功导入后：默认展开，宽度约 `min(270, max(230, window.width * 0.18))`。
- 顶部显示当前题单名称、`已完成/总数` 和进度条；完成时进度条转为绿色。
- 每行只显示题目编号和原题目标题。
- 当前活动题目高亮，使用左侧蓝色细条和低对比选中底色。
- 悬停有轻微背景反馈；长标题省略并在悬停时显示完整 ToolTip。
- 独立 `ListView` 滚动，不影响编辑器。
- 右侧边缘有 `‹` / `›` 收起/展开控件，实际尺寸为 24×54px（原 16×36px 放大 50%）；收起后保留 32px 轨道，数据和 ListView 滚动位置保留。
- 再次从巅峰之路导入会直接替换数组，不合并旧题单，并自动展开。

进度计数使用当前 KIDE 账号的 `KideAccount.solvedProblems`，不是导入时冻结的 `completed` 标记；账号 solved 仓库变化时，分子和进度条会实时刷新。

## 题目切换

侧边栏点击调用既有：

```qml
problemSheet.openProblem(oj, problemId)
```

该路径继续使用 `OJManager::openProblem` / provider 的题目加载、样例、时间/内存限制、缓存、运行和提交上下文。没有第二套题目加载实现。

Main 中的 `selectTopicProblem()` 维护一个待处理目标：

- 正常点击：立即开始加载；
- 当前题目仍在加载时再次点击：只保留最后一个目标；
- 当前加载结束后再启动最后目标，避免旧请求返回覆盖新选择；
- 加载失败时沿用现有 `ProblemSheet` 错误处理，不伪造成功，不修改活动提交 ID。

再次点击当前题目也会再次调用 `openProblem`，执行刷新而不是直接忽略。

## 代码编辑器保护

导入和切题路径不会调用：

- `App.openDocument`
- 编辑器模板生成
- 当前文档替换
- 编辑器重建
- 编译/运行状态清空

侧边栏宽度变化只会改变编辑器可用宽度，不修改文档模型、代码内容、撤销历史或当前文件。

截图：

![导入 15 道题，顶部显示标题与 15/15 进度](screenshots/problem_sidebar_import.png)

![点击题目后 Problem Sheet 与高亮](screenshots/problem_sidebar_switch.png)

![收起后的 32px 轨道](screenshots/problem_sidebar_collapsed.png)

## 验证

- 使用真实生产测试账号把 `图论基础` 子树 15 道不同题目标记为已解决；
- `图论基础` 显示绿色 `22/22`；
- 双击后侧边栏出现，题目按先序和首次出现顺序显示；
- 未自动打开第一题；
- 编辑器代码保持原样；
- 另用内置 fixture 的 `P1002` 验证侧边栏点击：Problem Sheet 显示 P1002 及对应题面，侧边栏 P1002 高亮，编辑器模板代码保持原样；
- 收起控件实际点击后宽度变为 24px 轨道；
- 临时账号已删除，生产用户数恢复为 4。

```text
Debug CTest     24/24 passed
Release CTest   24/24 passed
```

## 尚未解决

- 侧边栏题单只保存在当前 KIDE 进程内，重启客户端后不会恢复；本次需求没有要求跨进程持久化。
- 双击导入依赖真实完成状态；验收完整“所有子知识点绿色”场景时需要使用有相应 solved 数据的账号。
