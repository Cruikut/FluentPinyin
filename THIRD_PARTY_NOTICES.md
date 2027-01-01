# 第三方组件与数据

[返回首页](README.md) · [项目许可](LICENSE)

MIT 许可适用于流光拼音的自有代码。下列组件、数据和衍生材料保留其原始版权声明及许可。各源文件的文件头中另有作者和数据来源说明。

| 项目 | 在流光中的用途 | 许可及来源 |
| --- | --- | --- |
| [librime 1.18.0](https://github.com/rime/librime/releases/tag/1.18.0) | `native/rime.dll` 与 API 头文件 | [BSD 3-Clause](native/librime-LICENSE.txt) |
| [雾凇拼音](https://github.com/iDvel/rime-ice) | [基础词表](assets/cn_dicts)、[双拼规则](assets/spelling)、拼音读音数据 | [GPL-3.0](assets/rime-ice-LICENSE.txt) |
| [OpenCC](https://github.com/BYVoid/OpenCC) | [繁体转换词表](assets/opencc) | [Apache-2.0](assets/opencc/LICENSE) |
| [Phosphor Icons](https://github.com/phosphor-icons/core) | [界面图标](assets/phosphor) | [MIT](assets/phosphor/LICENSE) |
| LiquidGlass.WinUI3 · JamesLinYJ | [玻璃取样算法的 CPU 移植](src/software.h) | [MIT](native/liquidglass-LICENSE.txt) |
| [FrequencyWords](https://github.com/hermitdave/FrequencyWords/tree/525f9b560de45753a5ea01069454e72e9aa541c6/content/2018/en) | 英文频率词表的筛选、补充与编译索引 | [CC BY-SA 4.0](assets/english/LICENSE.txt) · [来源与修改](assets/english/NOTICE.txt) |
| [Unicode Emoji 18.0](https://www.unicode.org/Public/18.0.0/emoji/emoji-test.txt) 和 [CLDR 49.1.0](https://github.com/unicode-org/cldr-json/tree/49.1.0) | 表情序列及中文短名 | [Unicode License v3](assets/unicode/LICENSE.txt) · [数据说明](assets/unicode/README.md) |
| [白霜拼音](https://github.com/gaboolic/rime-frost/tree/c3618f22c208846f9f73ef145e9659be29f0d9b4/cn_dicts_cell) | 用户按需下载的专业词库，未预装 | GPL-3.0 · [下载清单与校验值](src/extras/ProfessionalPacks.cs) |

随附的 librime 构建还包含以下插件。版本标识来自上游发行包。

- [librime-lua](https://github.com/hchunhui/librime-lua/tree/6da5d6c) · [许可](docs/upstream/librime-lua-LICENSE.txt)
- [librime-octagram](https://github.com/lotem/librime-octagram/tree/57d18b9) · [许可](docs/upstream/librime-octagram-LICENSE.txt)
- [librime-predict](https://github.com/rime/librime-predict/tree/920bd41) · [许可](docs/upstream/librime-predict-LICENSE.txt)

本仓库随附的 `native/rime.dll` 的 SHA-256 为 `D475B0DCCAFDB73DFBD9459325283513CE503D1F592158E8D8735BD56E9BE6F9`。

流光选取了基础词表和四套双拼代数规则，使用[自有配置](assets/fluent_lite.schema.yaml)生成输入方案，并增加[项目词条](assets/fluent_lite.dict.yaml)。[词库构建脚本](scripts/dictionary.ps1)会分别生成常规、参考和补全配置。使用的文本词表、修改内容和构建脚本均随本版本源码提供。
