<picture>
  <source media="(max-width: 600px) and (prefers-color-scheme: dark)" srcset="docs/brand/themes-mobile-dark.png">
  <source media="(max-width: 600px)" srcset="docs/brand/themes-mobile.png">
  <source media="(prefers-color-scheme: dark)" srcset="docs/brand/themes-dark.png">
  <img src="docs/brand/themes.png" width="100%" alt="流光拼音 Fluent Pinyin · 同一组候选从上到下依次为 Windows 云母、柔雾玻璃（磨砂玻璃）和液态玻璃">
</picture>

<p align="center">
  <a href="https://github.com/Cruikut/FluentPinyin/releases/download/v1.3.0/FluentPinyinLite-1.3.0-Setup-x64.exe"><strong>下载 Windows x64 版</strong></a>
  &nbsp; · &nbsp; <a href="https://github.com/Cruikut/FluentPinyin/releases/tag/v1.3.0">v1.3.0</a>
  &nbsp; · &nbsp; <a href="docs/INSTALL.md">安装指南</a>
  &nbsp; · &nbsp; <a href="docs/AI.md">配置 AI</a>
</p>

**流光拼音**把简繁输入、英日翻译和 AI 联想放进同一条候选栏。平时只占一行，查词义、换写法、选假名都不用离开输入框。

**C++ 原生后台 · 开源 Rime 引擎 · 10.5 MiB 安装包**　全拼、双拼和繁体转换离线可用，AI 按需开启。

## 三种主题，同一组候选

- **云母 · Windows Mica**　默认主题。Windows 合成的底色能遮住下方文字，适合在长文档里打字。
- **柔雾玻璃 · 磨砂玻璃**　把背景细节柔化，保留壁纸的色彩。适合在图片、视频上方看清候选词。
- **液态玻璃 · Liquid Glass**　中心通透，边缘折射背景光线。透明度、模糊和底色都能单独调整。

右击候选栏，在「候选窗材质」中切换。换上自己的壁纸，就能实时对比三种效果。[首图预览说明](docs/PERFORMANCE.md#页面示例的来源)

## 中文输入时，英文和表情也能直接选

在中文模式输入 `antigr`，用空格选中 **antigravity**。要保留刚才键入的字母，按回车即可。中文、英文和 Emoji 共用原来的候选编号。

<img src="docs/screenshots/inline-english.png" width="520" alt="输入 antigr，antigravity 排在第一项，后面仍是中文候选">

输入 `pingguo`，按 <kbd>1</kbd> 选「苹果」，也可以按对应数字插入 🍎。这两项功能都在本机运行，可在「输入习惯」里分别关闭。

<img src="docs/screenshots/inline-emoji.png" width="474" alt="输入 pingguo，苹果是第一项，红苹果表情是第三项">

<details>
<summary><strong>表情库与模糊音</strong>　分类浏览、肤色筛选、八组读音单独调整</summary>

用 <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>E</kbd> 打开表情和符号库。点击左下角的分类名，或用 Ctrl 加左右方向键切换。共收录 3,963 个完整表情序列和 9 个组件。字体不支持的项目会显示短名或地区码，选择后仍插入完整字符。

<img src="docs/screenshots/emoji-groups.png" width="510" alt="表情分类和肤色筛选">

打开「输入习惯 → 模糊音」，只选自己容易混淆的读音。比如只开 n/l，就不会同时混淆前后鼻音。

<img src="docs/screenshots/fuzzy-groups.png" width="750" alt="分别调整五组声母和三组韵母">
</details>

## 一组拼音，四种写法

输入 `ruanjian`，接下来只需选词。

| 想输入 | 怎么选 |
| --- | --- |
| **软件** | 按 <kbd>1</kbd>，选中第一个中文候选。 |
| **軟體** | 按 <kbd>Shift</kbd> + <kbd>1</kbd>，仅这次上屏用繁体。 |
| **software** | 按反斜杠 <kbd>&#92;</kbd> 展开译文，在 EN 行选英文。 |
| **ソフトウェア** | 按反斜杠，在 JP 行选日文。 |

繁体跟着候选序号走。想选第三个词，就按 <kbd>Shift</kbd> + <kbd>3</kbd>。可选通用繁体、台湾繁体用词或香港繁体，上例使用台湾用词。

### 点开译文，选词义和读音

<picture>
  <source media="(max-width: 600px) and (prefers-color-scheme: dark)" srcset="docs/screenshots/choices-mobile-dark.png">
  <source media="(max-width: 600px)" srcset="docs/screenshots/choices-mobile.png">
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/choices-dark.png">
  <img width="100%" src="docs/screenshots/choices.png" alt="英语一词多译，工作可以选 work、job 或 career。日语的明天可以选明日、あした或アシタ。">
</picture>

**英语一词多译**　写「工作」时，谈手上的事可以用 `work`，说一份职位可以用 `job`，说职业生涯则用 `career`。点开英文，读完中文释义再选。

**日语原文与假名**　点开「明日」，可直接上屏「明日」（原文）、「あした」（平假名）或「アシタ」（片假名）。日语栏默认优先显示汉字假名混写，例如「我知道了」写作「分かりました」。在「输入习惯」里也可选择优先显示「日语原文」。

内置 116 个离线词条。开启 [AI 翻译](docs/AI.md)后，还能结合前文翻译更多词句。用键盘时按 <kbd>Tab</kbd> 切换行，按数字选词。

## AI 联想，结合前文选对同音词

和队友说「这局我选」，接着输入 `yasuo`。本地候选里，「压缩」排在「亚索」前面。开启 **AI 自动联想** 后，模型可以结合前文推荐「亚索」。如果它排到第一，按空格就能上屏。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/ai-yasuo-dark.png">
  <img src="docs/screenshots/ai-yasuo.png" width="604" alt="输入 yasuo 时，本地第一项是压缩，第二项是亚索。模拟联想结果返回后，亚索排第一，压缩排第二。">
</picture>

<sub>图中模拟了开启自动热搜、有搜索来源佐证且尚未选词的情况。普通联想会补在首屏末位，实际结果取决于模型、词库和前文。</sub>

- **遇到新词**，还可开启 **AI 自动热搜**，让支持联网检索的模型核对新词、热梗和专名。
- **打字时**，本地候选先显示。停顿后才发送联想请求，继续输入会取消过时结果。停顿时长和最短间隔都可以调。
- **选词时**，悬停查看释义。还可以允许模型参考最多三个当前候选，帮助区分同音词。
- **写完后**，可以让 AI 接着前文续写，或选中文字按 <kbd>Alt</kbd> + <kbd>C</kbd> 预览纠错建议，确认后再替换。

支持 DeepSeek、OpenAI 兼容接口和 Gemini。自动热搜需使用支持该功能的 DeepSeek 官方模型。**AI 默认关闭**。启用后，服务商可能收到未上屏的拼音、候选、近期中文或选中文字，并可能计费。[配置 AI](docs/AI.md) · [查看数据发送范围](PRIVACY.md)

## 轻量运行

输入后台用 C++ 和 Rime 处理拼音，文字由 DirectWrite 绘制。高级设置和 AI 助手按需启动。云母由系统合成。两种玻璃都只取样候选窗下方的小块背景，画面静止时复用已有结果。

| v1.3.0 本机实测 | 测试结果 |
| --- | --- |
| 只显示桌面状态栏，后台空闲 | 总工作集 **25.39 MiB**，其中私有工作集 **4.64 MiB** |
| 64 位应用与输入后台的按键往返 | 中位数 **0.45 毫秒**，共 361 次按键 |

以上是隔离测试，按键往返不含屏幕绘制和联网时间。实际占用会随词库、输入场景和已开启的组件变化。[测试方法与原始数据](docs/PERFORMANCE.md)

<details>
<summary><strong>外观设置与桌面状态栏</strong>　预览三种主题，调整字体和选中效果</summary>

右击候选栏打开设置，选择云母、柔雾玻璃或液态玻璃。三种主题都能调整字体、字号、候选数量和选中标记的颜色。「材质与动效 → 候选栏动画」可以单独关闭动画，重新打开时恢复原先时长。

<img src="docs/screenshots/ui-main.png" width="800" alt="外观设置支持实时预览、字体、字号、候选数和选中底色调整">

右击托盘图标可切换到桌面状态栏。拖动左侧短竖线移动，点齿轮打开设置。换用其他输入法时，状态栏会自动隐藏。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/bar-1-1.png">
  <img src="docs/screenshots/bar-1-0.png" width="225" alt="桌面状态栏提供中英、标点、快捷短语和设置入口">
</picture>
</details>

<details>
<summary><strong>拼写、个人词库与可选补词</strong>　支持四种双拼和独立专业词库</summary>

- 全拼之外，还支持小鹤、自然码、微软和搜狗双拼。用小鹤输入「你好」可以键入 `nihc`。
- 可以设置连选几次才提升排名、临时偏好多久恢复。跨两个日期多次选中可形成长期偏好，同码改选别的词会逐步降低旧偏好的权重。
- 支持导入、启用、停用或移除多份自定义词库。游戏、医学与药学等专业词库按需下载。
- v1.2.6 默认关闭「补全未输入的后续词」。开启后保留前三个常规位置，同一串拼音最多补两项。[查看示例](CHANGELOG.md)
</details>

## 开始使用

适用于 **Windows 11 x64**。安装包未签名，需要管理员权限。覆盖安装保留设置与个人词库，升级后请重新打开之前运行的应用。要卸载可从开始菜单选择「卸载流光拼音」，或运行安装目录中的 `Uninstall.exe`。[卸载说明](docs/INSTALL.md#卸载)

安装后按 <kbd>Win</kbd> + <kbd>空格</kbd> 切到「流光拼音 · 轻量版」。在新开的记事本里输入 `nihao`，按空格试试。

<details>
<summary>查看常用快捷键</summary>

| 操作 | 默认按键 |
| --- | --- |
| 中英文切换 | 轻按 <kbd>Shift</kbd> |
| 翻页 | <kbd>−</kbd> 和 <kbd>=</kbd> |
| 展开更多候选 | <kbd>Ctrl</kbd> + <kbd>↓</kbd>，或点候选栏右侧箭头。每行可设 4 到 8 项，最多三行。 |
| 中英标点 | <kbd>Ctrl</kbd> + <kbd>&#96;</kbd> |
| 快捷短语 | 在设置中添加缩写，输入 `/hf` 等短码后选择插入，自己按回车发送。 |
| 表情与符号 | <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>E</kbd> |

<img src="docs/screenshots/expanded-5.png" width="488" alt="展开三行候选，保留数字选词和翻页">
</details>

[安装与排障](docs/INSTALL.md)　·　[完整使用说明](installer/guide.txt)　·　[从源码构建](docs/BUILD.md)　·　[版本记录](CHANGELOG.md)　·　[反馈问题](CONTRIBUTING.md)

项目自有代码采用 [MIT 许可](LICENSE)。Rime 引擎、雾凇拼音词库和其他第三方材料保留[各自的许可](THIRD_PARTY_NOTICES.md)。
