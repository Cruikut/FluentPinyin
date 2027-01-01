# 表情面板数据

`emoji-data.inc` 包含 Unicode Emoji 18.0 的 3,963 个完整表情序列和 9 个组件，使用简体中文短名称。选中复合表情时插入整条 Unicode 序列，包括肤色、变体选择符和连接符。

面板初始显示全部表情。左下角的分类按钮可以选择笑脸、人物、动物、美食、旗帜或肤色等分类。按 Ctrl + 左右方向键可切换分类。方向键选择，回车确认，Esc 返回。上一版的首批 180 个表情及普通符号沿用原有编号，避免升级后「收藏」「最近」对应其他条目。

表情图像按需使用本机字体渲染。部分 Windows 版本缺少新表情或地区旗帜图形，面板会尝试显示中文短名或地区码。插入后的显示效果取决于目标应用和字体。

## 来源与许可

- [Unicode Emoji 18.0 官方键盘测试数据](https://www.unicode.org/Public/18.0.0/emoji/emoji-test.txt) 中的 `fully-qualified` 和 `component` 条目。未重复列出同一表情的非完整限定形式。
- [Unicode CLDR 49.1.0 中文标注](https://github.com/unicode-org/cldr-json/blob/49.1.0/cldr-json/cldr-annotations-full/annotations/zh/annotations.json)与[衍生标注](https://github.com/unicode-org/cldr-json/blob/49.1.0/cldr-json/cldr-annotations-derived-full/annotationsDerived/zh/annotations.json)中的短名。
- 数据保留 [Unicode License v3](LICENSE.txt)。许可随安装包提供。程序不附带系统字体文件。

## 开发者复核

常规编译直接读取生成文件，无需 Python、联网或下载词库。要单独复核数据，在仓库根目录运行 `python scripts/generate-emoji.py --check`。首次运行会将上述三个固定版本的数据下载到 `.cache/emoji` 并核对 SHA-256。也可用 `--inputs` 指向事先放好 `emoji-test.txt`、`base.json` 和 `derived.json` 的目录。

生成器保留已有条目的顺序，新条目只追加。显示分类和短名检索使用独立索引。升级数据时保留既有的 `emoji-data.inc`，更新生成器中的版本、校验值及条目数，重新生成后复核持久编号、分类和许可证。
