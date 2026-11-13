# KIDE 幸运纸星素材管理

## 实际素材库

当前开发者素材源：

```text
D:\paperstars
```

本次实际扫描结果（2026-11-13）：

```text
原始图片：94（另有 6 张 preview JPG，已排除）
单颗纸星：94
预览/合集/说明：不计入
完全重复：0
待复核：0
失败：0

gray   14
red    13
orange 13
yellow 12
green  13
cyan   12
blue    6
purple  6
black   5
```

输出：

```text
D:\paperstars\
    gray\gray_star_1.png ...
    red\red_star_1.png ...
    ...
    catalog.json
    catalog.csv
    _reports\
        all_colors_preview.jpg
        <color>_preview.jpg
        summary.json
        sync.json
```

原图始终保留在原目录，工具只复制，不移动、不删除原图。

运行时实测：94 张素材首次扫描约 **7 ms**（本机 Debug 构建，只读文件头，不提前解码全部图片）。

## 运行

```powershell
# 只扫描/分类，不写文件
& D:\ana\python.exe tools\paperstars\organize_paperstars.py --dry-run --verbose

# 正式增量导入
& D:\ana\python.exe tools\paperstars\organize_paperstars.py

# 导入并同步到 KIDE 构建/发布资源
& D:\ana\python.exe tools\paperstars\organize_paperstars.py `
  --sync-dir D:\KIDE\assets\paperstars
```

## 分类规则

1. 目录中的 `catalog.json` 记录（避免重复导入）。
2. 明确的英文文件名：`red_star_3.png`、`star_red_3.png`、`grey_star.png`。
3. 明确的中文文件名：红/橙/黄/绿/青/蓝/紫/黑/灰/银灰/翡翠/青金等。
4. 无颜色名时，使用主体颜色直方图；低饱和主体归灰/黑。
5. 置信度不足时复制到 `_needs_review`，不强行分到九色。

明确文件名优先，但视觉确认的例外记录在工具顶部的 `DEFAULT_OVERRIDES`：
例如 `KIDE_PaperStars_9/star_black.png` 实际是银灰色，已按视觉改为 gray；原文件名和原因保留在 catalog。

## 稳定编号

已有：

```text
red/red_star_1.png
red/red_star_2.png
red/red_star_3.png
```

新增一套 red 素材后，只追加：

```text
red/red_star_4.png
```

不会重排已有文件。输出目录和 `_reports` 在扫描时被排除，避免把生成文件再次导入。

## 技术规格

- 1024×1024 RGBA PNG。
- 主体按 Alpha 包围盒居中，最长边统一约 800px，不拉伸。
- 保留原透明背景；不做重绘、不做风格修改。
- 所有输出使用稳定英文名 `<color>_star_<n>.png`。

## 同步到 KIDE

`--sync-dir D:\KIDE\assets\paperstars` 会：

- 只复制 catalog 中状态为 imported 的图片；
- 校验每张输出图片的 SHA-256；
- 写入 `manifest.json`；
- 不删除目标目录中与素材无关的文件。

`CMakeLists.txt` 在构建后把 `assets/paperstars` 复制到构建目录；`scripts/publish.ps1` 会复制到 `D:\KIDE-Publish\assets\paperstars` 并检查九色目录和 manifest。

运行时不依赖 `D:\paperstars`，只读取：

```text
KIDE.exe 所在目录\assets\paperstars\<color>\*.png
```

如果九色目录缺失/为空/图片损坏，`AcStarAssetManager` 返回空，QML 自动回退到原 `star_*.png`。

## 新增素材流程

```text
把新主题目录复制到 D:\paperstars
→ 运行 organize_paperstars.py
→ 查看 _reports 联系表
→ 运行 --sync-dir
→ 重新构建/发布 KIDE
```

KIDE 启动后按需扫描；如果 KIDE 正在运行，重新启动即可看到新增素材。当前不引入文件监听或服务器通信。

## 自测

```powershell
& D:\ana\python.exe tools\paperstars\selftest.py
```

自测使用临时目录，不接触 `D:\paperstars`，验证标准文件名、预览排除、重复跳过、稳定追加编号和输出目录防递归。
