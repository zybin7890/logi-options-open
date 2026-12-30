# Logi Options Open

**LogiNative 0.2.1 · Linux x86_64 试用版**　[下载与安装](linux/README.md) · [获取最新通过测试的构建](https://github.com/zybin7890/logi-options-open/actions/workflows/build.yml?query=branch%3Amain+is%3Asuccess)

[下载 LogiNative 0.2.1 · Windows x64 原生版](https://github.com/zybin7890/logi-options-open/releases/download/windows-native-v0.2.1/LogiNative-0.2.1-Windows-x64.zip) · [版本和升级说明](windows-native/README.md)

> **声明：本项目为独立第三方实验性软件，不是 Logitech / 罗技官方软件，尚不成熟，目前仅提供 MX Master 3S（Master 系列）基础功能；无账号、广告、营销与遥测，不提供任何担保。**

最新 Windows 纯 Win32 / C++26 版本见 [windows-native](windows-native/README.md)（139 项离线与环回单测通过），包含独立构建入口、连续媒体手势、Flow 跨屏发现与剪贴板、Bolt/蓝牙配对、OSD 通知、`.lp5`/`.lp4` 动作环备份、系统托盘（`--tray`）、原版 `settings.db` 一键导入及中英双语界面。Linux 使用 Qt 6 原生界面，提供 GNOME 和 KDE Wayland 桥接。

**独立第三方、实验性、尚不成熟。与 Logitech / 罗技无隶属关系，未获其认可或支持。**

原生鼠标设置与改键工具，面向支持 HID++ 2.0 的 Logitech Master 系列鼠标，**当前主要面向 MX Master 3S 的基础配置与改键**。Windows 和 Linux 直接编译同一份 `ui/` C++26 / Qt6 Widgets 界面与资源（Windows 另有纯 Win32 无 Qt 独立候选），不使用浏览器壳，也不含账号、广告、营销或遥测。

两端均可复用程序旁 `assets/` 中的 `side.png`、`front.png`、`back.png`、`firefox.png`、`chrome.png` 和 `wps.png`，缺少时使用内嵌素材。公开仓库不包含从官方软件提取的图片或专有字体。

> 功能不完整，错误可能导致自定义按键、滚轮或手势暂时失效。免责声明只需首次确认一次，GUI 与 CLI 共用本机记录，重启和升级不重复显示；拒绝则退出，不接管设备。软件不提供担保。请保留停止后台和恢复标准输入的方法。

## 尚未实现与尚未实机验证清单

为避免误解，以下列出当前**明确未实现**及**仅有代码/单测、尚未完成实机或完整环境验证**的项目：

### 尚未实现
- **固件更新（OTA / DFU 升级）**。
- **官方账号登录、云端配置同步与官方生态插件**（不支持 Adobe 等专用软件深度插件宿主集成、Logi AI Prompt Builder、Logi Voice 语音及官方插件市场）。
- **其他品类的罗技外设与非 HID++ 2.0 老设备**：仅适配 MX Master 3S（Master 系列）基础鼠标能力；未适配罗技键盘（MX Keys/Mechanical 等）、摄像头、耳机或轨迹球专属布局。

### 已实现但尚未完整实机/长期验证
- **Logi Flow 跨屏切换与剪贴板同步**：仅在本机通过 `127.0.0.1` 双实例环回与协议单测，**尚未在两台独立物理电脑间完成跨机实测**。
- **Bolt 配对与系统蓝牙新增连接**：已完成接收器槽位扫描、配对锁寄存器与蓝牙设置页跳转逻辑，**尚未实测从零配对新鼠标/新接收器的完整流程**。
- **原版 `settings.db` 一键导入**：解析逻辑已过单元测试，**未对全部用户历史库做逐项覆盖导入验收**。
- **长期稳定性、整机重启自启与全量连续手势校准**：已修复通知队列溢出死锁与休眠唤醒恢复（通过离线单测），但**跨多日休眠/唤醒浸泡、整机冷重启自动接管及全部手势细微手感仍待持续实机验证**。
- **Linux 真实鼠标硬件验证**：Linux 仅在虚拟桌面与虚拟内核输入环境中完成桌面/协议测试，**尚未连接物理 MX Master 3S 完成真机验收**（原生 Wayland 下的物理鼠标亦待验收）。

## 平台状态

| 功能 | Windows | Linux（实验性） |
|---|---|---|
| 原生设置界面 | LogiNative Win32，另有 Qt 版 | LogiNative Qt 6 |
| 电量、DPI、SmartShift、滚轮参数 | 已实现；MX Master 3S + Bolt 本机验证 | 已移植；需要 Linux 实机验收 |
| 全局按键、拇指滚轮、四向手势 | 已实现；本机验证 | hidapi + uinput 后端；需要实机验收 |
| 应用专属配置、全局快捷键 | 已实现 | X11；原生 GNOME/KDE Wayland 已通过实际桌面交互测试，鼠标硬件待验收 |
| Smart Actions、Actions Ring | 桌面编辑器、`DateTime`/`Widget`/`HostSwitch` 等动作、`.lp5`/`.lp4`/`.ini` 导入导出与槽位拖拽 | 结构化动作编辑、序列、原生环形菜单与子目录；原生剪贴板文本输入 |
| HTTP API / MCP stdio / CLI | 已提供 | 已适配支持的 Linux 命令 |
| Flow、配对、HUD 通知、托盘/配置迁移 | `windows-native` 已实现（Flow 已完成本地环回与协议单测；多机跨屏与蓝牙真机配对流程待多机验收）；固件更新不支持 | 已实现：系统托盘（`--tray` 与关闭最小化到托盘）、开机自启（`~/.config/autostart`）、可调后台日志级别（`off|error|info|debug`）、freedesktop DBus HUD 通知、`settings.logi` 云同步（本地 OneDrive/Google Drive 目录、WebDAV ETag 与 Google Drive OAuth）、Options+ `settings.db`/JSON 一键导入、Bolt/蓝牙配对助手、Flow 局域网发现与剪贴板同步；固件更新不支持 |

Windows 设备验证来自本项目开发过程；不意味着所有 Logitech 设备均兼容。Linux 的桌面/内核输入测试不等于鼠标硬件测试。Wayland 的应用识别、全局快捷键和 Text 输入通过原生 GNOME/KDE 桌面桥接实现，详见 [Linux 说明](linux/README.md#native-wayland-integration)。未启用对应桥接或缺少能力时明确拒绝相关配置，不用 Xwayland 冒充支持。[2026-11-11 验证记录](https://github.com/zybin7890/logi-options-open/actions/runs/43040247340)包含真实 GNOME/KDE Wayland 会话中的应用识别、快捷键释放顺序、Unicode 与连续文本输入、共享界面编辑以及 Ring 键盘焦点测试；测试没有连接物理鼠标。不要同时让 Solaar、logid 和本项目修改同一设备。

## Windows

使用发行包，解压到可写目录后运行 `logi-native.exe`。本项目独立访问设备，不需要安装原版 Options+。首次确认使用提示后启动后台；若原版正在运行，会临时暂停其界面和 Agent，避免同时接管鼠标。关闭设置窗口后，后台继续运行；在设置中停止试用或执行 `logi-cli.exe stop`，恢复标准设备上报，并仅在原版仍存在且曾被本项目暂停时恢复原版 Agent。不会安装原版、禁用原版服务或安装开机启动。

配置在程序旁的 `mappings.ini`。普通设置立即写入/热更新，无需点击“应用”。使用 `logi-native.exe --config "旧配置的完整路径"` 可以直接复用正在运行的后台配置，无需复制；仓库和发行包仅带通用示例，未包含开发者个人应用路径。两端界面均支持 `--config`，也可通过 `LOGI_OPTIONS_OPEN_CONFIG` 指定配置。

```powershell
.\logi-cli.exe disclaimer
.\logi-cli.exe accept-disclaimer
.\logi-cli.exe status-json
.\logi-cli.exe run-preview .\mappings.ini
# 另一个终端：
.\logi-cli.exe stop
```

停止所有改键后台后，可用 `logi-cli.exe recover-input` 恢复标准按钮/滚轮报告。恢复命令无需再次确认免责声明。

## Linux

在 [GitHub Actions](https://github.com/zybin7890/logi-options-open/actions/workflows/build.yml) 选择与系统匹配的包。Debian 13 amd64 使用 `loginative-debian13-amd64`，Ubuntu 24.04 amd64 使用 `loginative-linux-deb`。两者的 Qt 依赖包名不同，不能混用。解压下载的压缩包，在解压目录运行 `sudo apt install ./logi-options-open_0.2.1_amd64.deb`。

也可在目标发行版运行 `bash linux/packaging/build_deb.sh` 构建 `.deb`。安装内容包括 `/usr/bin/logi-options-open`、`/usr/bin/logi-cli`、`/usr/bin/logi-kde-provider`、udev 规则、systemd 用户服务及桌面入口。

- **系统托盘与 HUD 通知**：使用 `logi-options-open --tray` 启动到托盘（无系统托盘环境自动降级为正常窗口）；设置页提供“关闭窗口时最小化到系统托盘”与“桌面 HUD 通知”开关（持久化至 `ui-settings.ini`），DPI、SmartShift/逐行模式、配置/主机切换及低电量均通过 `org.freedesktop.Notifications` 发送通知。
- **原版 Options+ 导入**：设置页点击“导入 Options+”或运行 `logi-cli import-options-plus <settings.db|settings.json>`，可解析指针 DPI、高分辨率传感器、滚轮方向与平滑度、SmartShift 模式/灵敏度及拇指滚轮方向并写入 `mappings.ini`。
- **Bolt / 蓝牙配对与 Flow 同步**：Easy-Switch 页可查看 Bolt 接收器/主机槽位与本机蓝牙设备并启动桌面蓝牙配对设置（对应 CLI：`logi-cli pairing-status`、`logi-cli bluetooth-pair`、`logi-cli bolt-pair-open`）；Flow 页实现与 Windows 版兼容的 UDP 发现 + HMAC-SHA256 TCP 协议，支持局域网发现与剪贴板同步。

原有 TGZ 发行包为 Ubuntu 24.04 x86_64 构建，动态依赖系统 Qt6、hidapi 和 C++ 运行库，并非跨发行版通用的静态包。解压后运行 `bin/logi-options-open`；先按 [Linux 说明](linux/README.md) 配置设备访问权限。其他发行版建议从源码构建。

依赖：支持 C++26 的编译器、CMake 3.30+（建议 4.1）、Ninja、hidapi-hidraw 开发包；界面需要 Qt6 Widgets 与 DBus（GNOME 46 剪贴板 C 桥接为可选，缺少 `libmutter-14-dev` 时 CMake 自动跳过并保留 JS 扩展）。Ubuntu 24.04/26.04 示例：

```sh
sudo apt install clang-19 ninja-build libhidapi-dev libglib2.0-dev libwayland-dev libmutter-14-dev gobject-introspection libgirepository1.0-dev qt6-base-dev qt6-wayland libx11-dev libxtst-dev xvfb xauth openbox
python3 -m pip install --user 'cmake>=4.1,<4.2'
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++-19 -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
xvfb-run -a sh tests/run-linux-desktop-tests.sh build
./build/logi-options-open
```

仅构建后台/CLI：配置时加 `-DLOGI_BUILD_GUI=OFF`。安装可以使用 `cmake --install build --prefix ~/.local`；使用系统前缀的安装和设备访问规则需要自行进行管理员授权，不由 GUI 提权。

Linux 默认用户配置：`$XDG_CONFIG_HOME/logi-options-open/mappings.ini`，未设置时为 `~/.config/logi-options-open/mappings.ini`。可用 `LOGI_OPTIONS_OPEN_CONFIG` 指定另一路径。首次 GUI 启动会从 `default-linux.ini` 生成配置；命令行使用前可从仓库 Linux 目录复制示例。

```sh
./build/logi-cli disclaimer
./build/logi-cli accept-disclaimer
./build/logi-cli check-config linux/default-linux.ini
./build/logi-cli status-json
./build/logi-cli run linux/default-linux.ini
# 另一个终端：
./build/logi-cli stop
```

Linux 需要读写对应的 Logitech hidraw 设备及 `/dev/uinput`。参考 [Linux 说明](linux/README.md) 的设备权限和功能边界；不要用 `chmod 666` 开放所有输入设备。程序不自动提权，不自动终止其他鼠标软件。

从设置中启动后台或运行 `logi-cli run` 后，监督进程会在映射进程意外退出时重新加载配置。运行 `logi-cli agent-status` 可分别查看映射进程的 `pid`、监督进程的 `supervisor_pid` 和设备就绪状态 `ready`。要主动退出后台，可点设置中的“停止后台”或运行 `logi-cli stop`。

## 导入与导出配置

在“设置”页选择“导出配置”或“导入配置”。Windows 原生候选与共享 Qt 界面使用同一种 INI 备份：保留全部按键、应用配置、手势、Smart Actions 和动作环，以及界面已读取的 DPI、SmartShift、滚轮模式、方向和高分辨率参数。备份中的参数写在注释头内，普通旧 INI 也可导入。

导入先校验格式和动作；失败不覆盖现有配置。含设备参数的备份需连接鼠标并运行后台，导入后立即请求应用，并区分保存、后台确认和设备参数失败。备份中的应用路径、快捷键与动作不会被静默转换；跨平台不支持的动作由目标平台校验器拒绝。备份可能包含个人宏文本和路径，请自行选择是否分享。

## 本地 HTTP API 与 MCP

Python 3.10+ 标准库，无需 pip 运行依赖。Linux 的 bridge 从同目录或 PATH 查找 `logi-cli`；也可以设置 `LOGI_OPTIONS_OPEN_CLI`。从源码树启动时可先设置该变量指向 `build/logi-cli`。

```sh
python3 bridge.py serve --port 47126
python3 bridge.py mcp
```

HTTP 只监听 `127.0.0.1`，需要启动时输出的随机 Bearer token。MCP 默认只读，添加 `--write` 才暴露修改工具。首次免责声明必须先在 GUI 或 CLI 本地确认，API 不替用户确认。

| 接口 | 用途 |
|---|---|
| GET `/v1/status`、`/v1/hosts`、`/v1/agent` | 状态 |
| GET `/v1/config`、`/v1/log` | 用户配置/后台日志 |
| PUT `/v1/setting` | `{"setting":"dpi","value":1600}` |
| PUT `/v1/config` | `{"text":"完整 INI"}`，校验后保存并请求热更新 |
| POST `/v1/agent/start` | `{"takeover":true}`，Windows 临时接管原版；Linux 不关闭其他软件 |
| POST `/v1/agent/stop` | 停止后台并恢复本次转发 |
| POST `/v1/switch-host` | `{"slot":2}`，需要已配对且停止改键 |

`POST /v1/actions/preview` 接收 `{"sequence":"Ctrl+C;Wait(100);Ctrl+V"}`；Linux 后台返回 `accepted` 和 `action_id` 表示已入队，不能当作已完成。查询 `/v1/agent` 的 `pending_actions`、`last_completed_action`、`last_action_error` 观察执行。`POST /v1/ring/preview` 打开原生环形菜单。MCP 写入模式也提供这两项工具。

Linux 后台独占 HID，CLI/API 的设置与重载通过本地 IPC 等待确认；断线时 `ready:false`，后台尝试恢复连接。首次确认记录仅存本机用户配置目录，不上传数据；只有删除该记录或换用另一个系统账户才需要重新确认。

## 构建与验证

Windows：MinGW-w64 GCC 支持 `-std=c++26`，CMake 4.1+，Ninja，以及同工具链的 Qt6 Widgets。发行包使用 Qt 部署工具包含界面运行库；鼠标后台不链接 Qt：

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cd build && cpack
```

CI 分别构建 Windows 和 Linux。Linux 验收包括 Xvfb/Openbox 下的真实窗口/键盘/粘贴、Qt 鼠标键盘交互和配置落盘、生产后台循环的模拟设备测试、跨进程 CLI/HTTP/MCP，以及生产 uinput 输出到内核 evdev 的事件测试。内核输入不可用时不能计为通过；模拟 HID 不等于真实 MX Master 3S。界面截图与测试日志随 CI 上传。

## 资源与许可

鼠标示意图、应用占位图标可通过 `python3 tools/generate-assets.py` 重建。没有分发原版 Options+ 可执行文件、图片、专有字体、反编译文件、个人配置或访问凭据。依赖和商标说明见 [THIRD_PARTY.md](THIRD_PARTY.md)。

**Independent third-party project. Not affiliated with Logitech. Immature experimental software; no warranty. Windows device validation and Linux software-only validation are distinct.**

自有部分适用[自定义许可](LICENSE)，以 **AGPL-3.0-or-later** 为基础。**禁止商用，禁止用 Rust 改写或移植全部或部分内容。** 分发修改版须保留相同条款，分发二进制须按许可提供对应源码。通过网络提供修改版时，须向远程用户提供免费的对应源码下载。

Claude 相关限制参照 [MITNC-1.0 第 2 节](https://github.com/the-shop/mitnc/blob/main/versions/MITNC-1.0/LICENSE#L23-L79)。Anthropic、其关联方及为其利益运行的 Claude 等系统不获授权。独立用户在遵守其余条款、用途与 Anthropic 无关时可自选工具。Anthropic 不因此获得留存、训练或评测权。

本许可覆盖原创代码和原创示意图。第三方内容沿用各自许可。此前版本已经授予的权利不变。
