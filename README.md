# 桌角小院 · Desk Pet Yard

当前版本为 **0.1.1**。在 Windows 和 macOS 上领养栗棕小马或花斑小牛，给它起名字。它会在桌角散步、小跑，接受投喂，并在你设置的时间提醒你。

![栗棕小马和花斑小牛的五组动作](docs/pets-preview.webp)

## 开始试玩

1. 从 [GitHub Releases](https://github.com/xiaoshengxianjun/desk-pet-yard/releases/latest) 下载对应系统的 ZIP 并完整解压。macOS 打开 `DeskPetYard.app`，Windows 打开 `bin/DeskPetYard.exe`。首次启动会打开领养主窗口。
2. 选择栗棕小马或花斑小牛，输入 1 至 16 个字的名字，然后点「确认领养，带回桌角」。关窗或按 Esc 会退出，下次启动可以重新选择。成功领养后，再次启动会直接显示你的宠物。
3. 左键点宠物投喂，拖动宠物可以搬家。右键点宠物打开带头像和名字的菜单，在 Mac 上也可以使用辅助点按。Windows 托盘或 Mac 菜单栏的宠物图标提供同一组操作。
4. 点击「跑一跑」，宠物会保持当前高度，水平跑到本屏较远的一侧，再原路跑回出发点。点击「发疯（10 秒）」，小马或小牛会以两倍跑速沿一个方向跑 1 至 2 秒再随机转向。碰到屏幕边沿会立即转向，并重新计时。跑满 10 秒，它会从当时的位置慢慢走回住处。默认住处在右下角，把它拖到左下角后，它就会走回左下角。跑动或回家途中都可以按住并拖放搬家。
5. 打开「宠物大小」可选 60%、75%、100%、125%，默认 75%。切换后立即生效，重启会恢复。「切换宠物」会沿用名字和提醒。安静模式会暂停自主活动和来访。从「桌面位置 → 回到右下角」可以找回宠物。
6. 选择「提醒 → 定时提醒…」，保存一次、每天或工作日的提醒。原型同时保留一个计划，到期后可完成或推迟 10 分钟。
7. 两台电脑都运行原型时，接待方选「宠物串门 → 邀请好友的宠物…」，把复制的邀请交给好友。好友选择「用邀请去做客…」粘贴即可。两分钟内可使用一次，宠物做客约 30 秒。两端均可结束拜访。

[查看领养窗口](docs/adoption.png) · [查看宠物右键菜单](docs/pet-menu.png)

已起名的雾灰小马会自动变为栗棕小马。未命名的旧档会显示一次领养窗口，默认选中小马。确认后沿用原有提醒、投喂时间、安静模式和桌面位置。

关闭领养窗口会退出应用。已领养时，从宠物的右键菜单、Windows 托盘或 Mac 菜单栏选择「退出桌角小院」即可完全退出。Mac 版在领养和陪伴期间都使用菜单栏应用身份。重复启动会立即结束多余的进程。宠物名字、位置、种类、大小、上次投喂时间和提醒保存在当前用户的 SQLite 数据库中。托盘收起后进程继续运行；完全退出期间错过的提醒在下次启动后处理。

## 从源码构建

使用 Qt **6.8.3** 桌面开发套件或兼容的 Qt 6.8+，安装 Qt Quick / QML、Widgets、Network、SQL 和 SQLite 驱动。还需要 CMake 3.22+、Ninja 和对应的 C++17 编译器。普通构建直接使用仓库中的美术素材，生成宠物图集才需要 Blender。

### macOS

在终端运行。若 Qt 安装在其他位置，替换工具路径。

```sh
~/Qt/6.8.3/macos/bin/qt-cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$PWD/dist/native"
sh tools/sign_macos_dev.sh dist/native/DeskPetYard.app
open dist/native/DeskPetYard.app
```

本地 ad-hoc 签名用于开发验证。公开下载版需要开发者自己的 Developer ID 签名与公证；商店版使用对应的签名身份、配置描述文件和 App Store Connect。项目里的 bundle ID 是原型标识，发布时替换为持有的标识。

### Windows

在 **x64 Native Tools Command Prompt for VS 2022** 中运行，示例采用 Qt MSVC 桌面套件。使用 Qt MinGW 套件时请切换到匹配的 MinGW 工具链。

```bat
C:\Qt\6.8.3\msvc2022_64\bin\qt-cmake.bat -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
cmake --install build --prefix "%CD%/dist/native"
dist\native\bin\DeskPetYard.exe
```

开发构建生成单独的 `DeskPetYardTests`，由 CTest 执行。覆盖首次领养与旧档升级、动画和提醒、局域网邀请、并发启动、退出后释放锁，以及安静待机停止更新动画帧。测试默认使用临时存档和离屏渲染；正式包仅包含供用户启动的应用。CI 在 Windows 和 macOS 各构建一次并打包。交互式桌面验收见技术方案。

## 项目文档

- [业务功能与版本范围](docs/product.md)
- [技术选型、结构与验收](docs/architecture.md)
- [宠物美术资产与尺寸](docs/art.md)
