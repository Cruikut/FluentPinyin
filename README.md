<picture>
  <source media="(max-width: 600px) and (prefers-color-scheme: dark)" srcset="docs/brand/hero-mobile-dark.png">
  <source media="(max-width: 600px)" srcset="docs/brand/hero-mobile.png">
  <source media="(prefers-color-scheme: dark)" srcset="docs/brand/hero-dark.png">
  <img src="docs/brand/hero.png" width="100%" alt="流光拼音 Fluent Pinyin · 液态玻璃候选栏里，工作可选 work、job、仕事、しごと和シゴト">
</picture>

<p align="center">
  <a href="https://github.com/Cruikut/FluentPinyin/releases/download/v1.2.6/FluentPinyinLite-1.2.6-Setup-x64.exe"><strong>下载 Windows x64 版</strong></a>
  &nbsp; · &nbsp; <a href="https://github.com/Cruikut/FluentPinyin/releases/tag/v1.2.6">v1.2.6</a>
  &nbsp; · &nbsp; <a href="docs/INSTALL.md">安装指南</a>
  &nbsp; · &nbsp; <a href="docs/AI.md">配置 AI</a>
</p>

**流光拼音**把简繁输入、英日翻译和 AI 联想放进同一条液态玻璃候选栏。平时只占一行，查词义、换写法、选假名都不用离开输入框。

**C++ 原生后台 · 开源 Rime 引擎 · 10.3 MiB 安装包**　全拼、双拼和繁体转换离线可用，AI 按需开启。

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

## AI 联想，把新词带进候选栏

输入角色名「辛德拉」的拼音 `xindela`，本地词库可能先给出「新的啦」。开启 **AI 自动联想** 和 **AI 自动热搜** 后，模型可以结合拼音和前文，联网核对游戏角色名、热词和新词。结果直接进入候选栏，按平常的方式选词就行。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/ai-dark.png">
  <img src="docs/screenshots/ai.png" width="650" alt="同一串 xindela 拼音，联想前首选是新的啦，联想后为辛德拉，原有候选依次后移">
</picture>

<sub>示例使用本机回放的模拟搜索结果。只有来源充分、拼音匹配且还未开始选词时，云候选才有机会排到第一。实际结果取决于模型与词库。</sub>

- **打字时**，本地候选先显示。停顿后才发送联想请求，继续输入会取消过时结果。停顿时长和最短间隔都可以调。
- **选词时**，悬停查看释义。还可以允许模型参考最多三个当前候选，帮助区分同音词。
- **写完后**，可以让 AI 接着前文续写，或选中文字按 <kbd>Alt</kbd> + <kbd>C</kbd> 预览纠错建议，确认后再替换。

支持 DeepSeek、OpenAI 兼容接口和 Gemini。自动热搜需使用支持该功能的 DeepSeek 官方模型。**AI 默认关闭**。启用后，服务商可能收到未上屏的拼音、候选、近期中文或选中文字，并可能计费。[配置 AI](docs/AI.md) · [查看数据发送范围](PRIVACY.md)

## 轻量运行，玻璃效果按需调整

输入后台用 C++ 和 Rime 处理拼音，文字由 DirectWrite 绘制。高级设置和 AI 助手按需启动。在「候选栏」里选用液态玻璃后，程序只处理候选窗下方的小块背景，画面静止时复用已有结果。

| v1.2.6 本机实测 | 两次测试的结果 |
| --- | --- |
| 只显示桌面状态栏，后台空闲 | 总工作集 **22.93–23.83 MiB**，其中私有工作集 **4.02–4.36 MiB** |
| 64 位应用与输入后台的按键往返 | 中位数 **0.34–0.57 毫秒**，每轮 361 次按键 |

以上是隔离测试，按键往返不含屏幕绘制和联网时间。实际占用会随词库、输入场景和已开启的组件变化。[测试方法与原始数据](docs/PERFORMANCE.md)

<details>
<summary><strong>调出喜欢的玻璃质感</strong>　液态玻璃、柔雾玻璃和云母</summary>

新安装默认使用云母。右击候选栏，选「液态玻璃」，再调整中心透明度、模糊和底色。换一张预览壁纸，马上就能看出文字在不同背景上是否清楚。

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

适用于 **Windows 11 x64**。安装包未签名，需要管理员权限。覆盖安装保留设置与个人词库，升级后请重新打开之前运行的应用。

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
