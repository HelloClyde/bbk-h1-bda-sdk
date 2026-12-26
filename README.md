# BBK H1 Native BDA SDK

这是一个独立的 BBK H1（`Y100`）原生 BDA SDK，面向 MIPS little-endian
freestanding 应用。公开 API 都回溯到 H1 专用的静态证据和可观察测试；尚未完成实机验证的候选 API 仍放在 `reverse/`。

## 已验证运行时模型

- CPU 代码是 MIPS32 little-endian 平面镜像，正常应用从 `0x83C00020` 加载。
- `0x83C00000..0x83C0001F` 由固件在调用前初始化，包含五个服务表指针。
- BDA 头选择文件 payload 偏移，不声明运行时加载地址。
- 对话框、堆内存、文件系统、RGB565 图形和 80 Hz 单调时钟均通过独立模拟器探针。
- [系统确认框用法](docs/verified/message_box_api.md)包括“是／否”的默认焦点、返回值和游戏全屏模式下的调用顺序。
- 公开头文件位于 `sdk/include/`，逆向探针和候选布局位于 `reverse/`。

构建器支持单源探针和多源原生应用，也支持把一张 RGBA PNG 转成 H1 的四种菜单图标资源。

## 目录

```text
sdk/include/       已通过测试的公共 H1 API
h1_bda/            编译、打包、图标和校验实现
examples/          已通过模拟器测试的示例
docs/              验证行为和开发文档
reverse/           H1 专用探针、扫描器和证据
scripts/           工具链、验证和模拟器部署脚本
tests/             格式与构建回归测试
```

仓库不复制 9588 BDA 模板或复用 9588 固件 ABI 常量；9588 SDK 只用于研究方法参考。

English version: [README.en.md](README.en.md)

## H1-GBA 移植改进（此 fork）

补充 V1.41 原生游戏窗口/framebuffer、持续组合键、系统文件选择、校准触摸、
PCM 描述符与生命周期、系统音量设置/读取、RTC 日历、JIT 缓存同步，并改进混合 C/C++/汇编构建、
libgcc、构造函数和私有栈启动。通过 `#include "h1_v141.h"` 明确启用；
音频内部游标和 TCU5 高精度计时保留为实验接口。

用法、固件适用范围、测试与证据见 [原生游戏开发指南](docs/native-games.md)。
本 fork 的改进没有自动更换 H1-GBA 已发布版本使用的 SDK 子模块。

## 许可

原创源代码和文档采用 [Apache License 2.0](LICENSE)。验证截图及其中展示的第三方界面见 [NOTICE](NOTICE)。

## ESP32-S3 通用联网

新增可选的 `h1_esp32_*` API、完整 ESP32-S3 固件、选型/接线说明及 Wi-Fi 设置样例。生产使用不需要电脑/NAS常驻。原通信核心已有 H1+ESP 实测，新封装和样例验证边界另列。

[API and guide](docs/esp32.md) · [Build / flash tutorial](docs/esp32.md#从零安装-esp32-s3-构建环境) · [Hardware](docs/esp32-hardware.md) · [Firmware](sdk/esp32/README.md) · [Wi-Fi example](examples/esp32_wifi/README.md) · [Verification](docs/esp32-verification.md)

可选图片、AAC、点阵绘图、PCM及媒体运行库见[媒体接口](docs/media.md)。
