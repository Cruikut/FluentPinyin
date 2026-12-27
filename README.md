<picture>
  <source media="(max-width: 600px) and (prefers-color-scheme: dark)" srcset="docs/brand/hero-mobile-dark.png">
  <source media="(max-width: 600px)" srcset="docs/brand/hero-mobile.png">
  <source media="(prefers-color-scheme: dark)" srcset="docs/brand/hero-dark.png">
  <img src="docs/brand/hero.png" width="100%" alt="流光拼音 Fluent Pinyin · Windows 11 中文输入法 · v1.2.6">
</picture>

<p align="center">
  <a href="https://github.com/lvmongwuyin/FluentPinyin/releases/download/v1.2.6/FluentPinyinLite-1.2.6-Setup-x64.exe"><strong>下载 Windows x64 安装包</strong></a>
  &nbsp; · &nbsp; <a href="https://github.com/lvmongwuyin/FluentPinyin/releases/tag/v1.2.6">v1.2.6 发布说明</a>
  &nbsp; · &nbsp; <a href="docs/INSTALL.md">安装与排障</a>
  &nbsp; · &nbsp; <a href="PRIVACY.md">隐私说明</a>
</p>

**流光拼音**是一款为 Windows 11 设计的中文输入法。拼音留在输入框里，光标旁默认只显示一行五个候选。全拼、四种双拼、繁体转换和个人词库都能离线使用。AI 默认关闭，日常输入无需账号或 API 密钥。

## 输入到哪里，候选就跟到哪里

在 v1.2.6 中，输入 `jiaoshizige` 后按空格，得到「教师资格」。想让输入法顺便给出更长的词，可以打开 **输入习惯 → 补全未输入的后续词**。

**默认关闭**　只展示与当前输入匹配的候选。

<img src="docs/screenshots/strict.png" width="500" alt="补全关闭时，教师资格排在第一位，后面是教师、教室、礁石和教士">

**开启补全**　保留前三个常规位置，同一串拼音最多补两项，翻页不会再追加。

<img src="docs/screenshots/complete.png" width="619" alt="开启补全后，第四和第五项分别为教师资格证考试与教师资格认定">

补全结果由单独的只读会话查找。选中「教师资格证考试」不会把「教师资格」的短拼音记成整个长词的读音。上屏后的联想和 AI 续写各有独立开关。

## 从第一行字开始

安装后用 <kbd>Win</kbd> + <kbd>空格</kbd> 切到「流光拼音 · 轻量版」。在新开的记事本中输入 `nihao`，按空格，再输入 `shijie`，按 <kbd>1</kbd>。

| 想做什么 | 默认操作 |
| --- | --- |
| 切换中英文 | 轻按 <kbd>Shift</kbd> |
| 选词、翻页 | 空格选中当前词，数字按序号选词，<kbd>−</kbd> 和 <kbd>=</kbd> 翻页 |
| 同时看更多词 | <kbd>Ctrl</kbd> + <kbd>↓</kbd> 或点候选栏右侧的展开箭头，最多三行 |
| 临时输入繁体 | <kbd>Shift</kbd> + 数字，转换地区可在设置里修改 |
| 切换中英标点 | <kbd>Ctrl</kbd> + <kbd>&#96;</kbd> |
| 插入快捷短语 | 在设置中添加缩写，输入 `/hf` 这样的短码后选词，按回车发送由原应用处理 |
| 打开表情与符号 | <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>E</kbd> |
| 查看英日译文 | 有候选时按反斜杠 <kbd>\</kbd>，按 <kbd>Tab</kbd> 切换行 |

<details>
<summary><strong>候选栏和桌面状态栏</strong>　材质、字号、每行 4 到 8 项</summary>

右击候选栏打开外观设置。云母、柔雾玻璃和液态玻璃可以实时预览。选中标记的颜色、底色透明度、动效时长和快捷键也可以调整。

<img src="docs/screenshots/ui-main.png" width="800" alt="浅色候选栏和实时外观预览">

右击托盘图标，选择「切换到桌面状态栏」。拖动左侧短竖线移动，点齿轮进入设置。切换到其他输入法时，状态栏自动隐藏。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/bar-1-1.png">
  <img src="docs/screenshots/bar-1-0.png" width="225" alt="中英、标点、输入设置、快捷短语和设置入口">
</picture>
</details>

<details>
<summary><strong>拼写与词库</strong>　双拼、个人偏好、专业词库</summary>

- 全拼之外，还支持小鹤、自然码、微软和搜狗双拼。用小鹤输入「你好」可以键入 `nihc`。
- 连续选几次才提升排名、临时偏好多久恢复，都可以自己设定。跨两个日期多次选中可形成长期偏好，同码改选别的词会逐步降低旧偏好的权重。
- 支持导入多份自定义词库，分别启用、停用或移除。游戏、医学与药学等专业词库按需下载，不随安装包预装。

<img src="docs/screenshots/expanded-5.png" width="488" alt="展开三行候选，保留数字选词和翻页">
</details>

<details>
<summary><strong>英日翻译</strong>　英文义项、日语原文与假名</summary>

内置 116 个离线词条。单击英文可选词义，单击日文可选原文、平假名或片假名。启用 AI 翻译可查询更多词句。

| 英语 · 工作 | 日语 · 明天 |
| --- | --- |
| ![工作对应的 work、job 和 career](docs/screenshots/translation-en.png) | ![明天的日语原文与平假名、片假名选项](docs/screenshots/translation-jp.png) |
</details>

## 联网由你决定

可选的 AI 功能包括拼音联想、热搜、翻译、悬停释义、上屏后续写和划词纠错。开启后，部分功能可自动触发，服务商可能收到未上屏的拼音、候选或近期中文。请先了解[哪些内容会发出](PRIVACY.md)，再[配置模型和排除应用](docs/AI.md)。

## 安装与开发

适用于 Windows 11 x64。安装包约 10.3 MiB，未做代码签名，需要管理员权限。覆盖安装保留设置与个人词库，升级后请重新打开原来运行的应用。

[完整使用说明](installer/guide.txt)　·　[从源码构建](docs/BUILD.md)　·　[版本记录](CHANGELOG.md)　·　[反馈问题](CONTRIBUTING.md)

项目自有代码采用 [MIT 许可](LICENSE)。Rime 引擎、雾凇拼音词库和其他第三方材料保留[各自的许可](THIRD_PARTY_NOTICES.md)。
