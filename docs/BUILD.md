# 从源码构建

[返回首页](../README.md) · [第三方组件](../THIRD_PARTY_NOTICES.md)

## 构建环境

以下配置在 Windows 11 x64 上验证过。请使用可访问交互桌面的 PowerShell 7 会话运行，部分测试会创建临时窗口。

| 依赖 | 本次验证使用的配置 |
| --- | --- |
| Zig 0.14.0 | `zig.exe` 在 PATH 中，或解压至 `$HOME\.zig\zig-windows-x86_64-0.14.0\` |
| .NET SDK 8.0.428 | 脚本从 `$HOME\.dotnet\dotnet.exe` 和该目录下的 SDK 加载 Roslyn |
| .NET Framework 4.8 | 使用 Windows 的 Framework64、WPF 和 System.Web.Extensions 程序集 |
| Inno Setup 7 | 用环境变量 `ISCC` 指向编译器的完整路径 |

基础词表和预编译的 [librime](../native/librime-LICENSE.txt) 已随源码提供。构建不需要模型密钥或私人词库。

## 构建步骤

从干净的源码目录开始，在仓库根目录运行。按本机安装位置调整 `ISCC`。

```powershell
$env:ISCC = 'C:\Program Files\Inno Setup 7\ISCC.exe'
.\build.ps1
```

构建会生成字典和拼写配置，编译 32 位与 64 位文本服务组件、原生输入后台及按需调用的辅助程序，执行本地验证，最后制作安装包。输出如下。

- `artifacts/app/` 包含程序文件。
- `artifacts/last-verification.txt` 记录自动化测试结果。
- `release/` 包含安装包、独立卸载工具和对应的 SHA-256 文件。

`build.ps1` 不会在系统中注册输入法。运行测试时，输入引擎使用临时配置，模型接口使用本地模拟服务。测试通过后仍建议手动验证常用应用中的切换、上屏、焦点、升级与卸载。

如只需复测已构建版本的功能，可在根目录运行 `.\scripts\verify-features.ps1`。其中的 `COMPLETION_OK` 覆盖补词开关、简拼、两项上限、翻页及学习隔离。

构建会使用 [英文补全词表](../assets/english) 生成只读索引，使用已签入的 [Emoji 数据](../assets/unicode) 构建表情库。无需 Python 或实时下载。可在验证日志中检查 `INLINE_OK`、`FUZZY_GROUPS_OK`、`EMOJI_CATALOG_OK` 和 `ANIMATION_SWITCH_OK`。

## 源码导览

| 位置 | 内容 |
| --- | --- |
| [engine.h](../src/engine.h) · [segment.h](../src/segment.h) | 按键处理、切分、整句和候选排序 |
| [rime.h](../src/rime.h) · [dictionary.ps1](../scripts/dictionary.ps1) | 引擎会话和拼写配置 |
| [personal.h](../src/personal.h) · [dictionaries.h](../src/dictionaries.h) | 个人偏好与外部词库 |
| [tsf](../src/tsf) | Windows 文本服务桥接 |
| [assistant.h](../src/assistant.h) · [extras](../src/extras) | 异步请求、配置界面和 AI 服务 |
| [tests](../tests) | 输入、渲染、交互与回归测试 |
