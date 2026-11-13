# K 星素材目录

`catalog.json` 是客户端、服务器和所有发布版的统一皮肤身份来源。

## 当前内容

- catalog version: `2026-11-14.1`
- 9 个普通星：`kstar:plain:<color>`
- 94 个特殊星：`kstar:special:<color>:<six digit index>`
- 103 个槽位
- 256×256 缩略图：`thumbnails/`

## 生成

```powershell
& D:\ana\python.exe tools\kstars\build_catalog.py
```

脚本同时写入：

```text
assets/kstars/catalog.json
server/internal/kstars/catalog.json
```

两个文件必须保持一致。

## 新增素材

1. 将图片加入 `assets/paperstars/<color>/<color>_star_<new-index>.png`；
2. 更新 `assets/paperstars/manifest.json`；
3. 确认新编号从未用于其他图片；
4. 运行生成脚本；
5. 检查新 ID、缩略图和分类顺序；
6. 运行 `tst_kstarcollection` 与 Go catalog tests；
7. 更新服务器 Catalog 并重新部署 API；
8. 重新打包客户端 `assets/kstars`。

**不得重编号已发布文件。** 文件编号只是分配 ID 时的历史输入；发布后 ID 是身份，
路径可以变，ID 不能变。

## 缺失资源

服务器始终保存真实 `skin_id`。客户端找不到缩略图/原图时：

- 图鉴显示该槽位的纯色安全回退；
- 不把该 skin_id 改写为另一个 skin_id；
- 安装完整素材后自动恢复正确图片。

## 旧光点

旧 `kstar_atlas` / `KStarField` 不再由 CMake 打包，也不被新图鉴引用。
