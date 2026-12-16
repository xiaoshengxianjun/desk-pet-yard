# 桌角小宠

在桌面右下角养一只栗棕小马、花斑小牛、中华田园犬、橘纹小猫、青玉小龙、玉米小蛇、灰绒小鼠、金羽公鸡、奶油小兔或粉桃小猪。它会在桌边散步，跑累了回到你安置它的地方，也能在该喝水、休息的时候弹出提醒。日常陪伴和定时提醒都可以离线使用。

**下载 0.1.4**　[Windows x64](https://github.com/xiaoshengxianjun/desk-pet-yard/releases/download/v0.1.4/DeskPetYard-0.1.4-Windows-x64.zip) · [macOS](https://github.com/xiaoshengxianjun/desk-pet-yard/releases/download/v0.1.4/DeskPetYard-0.1.4-macOS.zip) · [发布说明](https://github.com/xiaoshengxianjun/desk-pet-yard/releases/tag/v0.1.4)

![中华田园犬与橘纹小猫散步、奔跑和进食的动作预览](docs/companions-preview.webp)

[查看小马和小牛的动作](docs/pets-preview.webp)

[查看小龙和小蛇的动作](docs/reptiles-preview.webp)

[查看小鼠和公鸡的动作](docs/barnyard-preview.webp)

[查看小兔和小猪的动作](docs/farm-preview.webp)

## 第一次领养

1. 完整解压下载的 ZIP。Windows 打开解压目录里的 `bin/DeskPetYard.exe`，macOS 打开 `DeskPetYard.app`。
2. 在「桌面宠物管理」选一只宠物，给它起一个 1 至 16 个字符的名字，点击「确认领养，带回桌角」。这时宠物才会出现在桌面。首次领养时关闭窗口或按 Esc，会退出并在下次启动时重新选择。
3. 领养后可以关掉管理窗口，宠物会继续陪伴。想换伙伴或改名，右键点击宠物，选择「桌面宠物管理…」。Windows 系统托盘和 macOS 菜单栏也有这个入口。

[查看领养窗口](docs/adoption.png) · [查看管理首页](docs/management.png)

## 和宠物互动

| 想做什么 | 怎么操作 |
| --- | --- |
| 投喂 | 单击宠物，或在右键菜单中选「投喂」。小马吃胡萝卜，小牛吃三叶草，小狗吃狗饼干，小猫吃小鱼干，小龙吃朱果，小蛇吃鸟蛋，小鼠吃葵花籽，公鸡吃玉米粒，小兔吃胡萝卜，小猪吃苹果。 |
| 搬家 | 把宠物拖到喜欢的位置，它会记住新住处。要搬回默认位置，选「桌面位置 → 回到右下角」。 |
| 散步或奔跑 | 右键选「散散步」或「跑一跑」。跑一跑会沿水平方向跑到较远的屏幕边缘，再原路折返。 |
| 发疯 10 秒 | 宠物会以两倍跑速随机转向，10 秒后从停下的位置走回住处。 |
| 调整大小 | 「宠物大小」提供 60%、75%、100%、125% 四档，默认 75%。 |

[查看宠物右键菜单](docs/pet-menu.png)

## 设置定时提醒

在「桌面宠物管理 → 定时提醒」点「新建提醒」，填写内容，选好**首次提醒的日期和时间**，再设重复频率。例如，想从今天 15:00 起每半小时起来走走，就把下次时间设为今天 15:00，勾选「重复提醒」并选「每半小时」。之后会在 15:30、16:00 等时间继续提醒。保存前可在表单底部核对首次触发日期。

- 可同时创建多条提醒，分别设置为仅一次、每半小时、每小时、每天或工作日（周一至周五）。双击列表中的提醒可以编辑，选中后可以删除。
- 到点后，宠物身边会出现气泡。默认停留 1 分钟，也可为每条提醒选 30 秒、2 分钟、5 分钟或 10 分钟。点击「确认」可提前关闭，同时到期的提醒会依次显示。
- 安静模式下，到期提醒会保留待看。收起宠物后，提醒通过可用的系统托盘通知。从宠物或托盘菜单的「提醒 → 查看待处理提醒」可以查看。完全退出期间错过的计划，会在下次启动时处理。

[查看提醒设置](docs/reminder-editor.png) · [查看提醒气泡](docs/reminder-bubble.png)

## 局域网串门

同一局域网里的两台电脑都运行桌角小宠、允许本地网络通信，并开启「允许宠物串门」后，宠物偶尔会自己去对方桌面做客，约半分钟后回家。接待方需要支持来访宠物的物种。

串门默认开启，可在首次领养时或「桌面宠物管理 → 串门设置」中关闭。关闭后，当前拜访立即结束，自己的宠物留在家里，也会谢绝来客。临时想专心工作，可以打开「安静模式」，暂停自主活动和串门。

## 存档与退出

名字、大小、住处、投喂时间和提醒保存在当前用户的本地 SQLite 数据库中。更换宠物会沿用原有名字、住处和提醒。旧存档里已命名的雾灰小马和旧版小狗会分别更新为栗棕小马和中华田园犬。未命名的旧档会在启动时进入领养流程。

要完全退出，在管理首页左下角、宠物右键菜单或系统托盘／菜单栏中选择「退出桌角小宠」。同一份用户存档只会运行一个实例。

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

当前 GitHub 发布流程使用 ad-hoc 签名。若自行分发经过公证的 macOS 版本，需要使用自己的 Developer ID 签名并完成公证。

### Windows

在 **x64 Native Tools Command Prompt for VS 2022** 中运行，示例采用 Qt MSVC 桌面套件。使用 Qt MinGW 套件时请切换到匹配的 MinGW 工具链。

```bat
C:\Qt\6.8.3\msvc2022_64\bin\qt-cmake.bat -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
cmake --install build --prefix "%CD%/dist/native"
dist\native\bin\DeskPetYard.exe
```

开发构建生成单独的 `DeskPetYardTests`，由 CTest 执行。覆盖首次领养与旧档升级、动画和提醒、多条提醒、局域网自动发现与双向关闭、并发启动、退出后释放锁，以及安静待机停止更新动画帧。测试默认使用临时存档和离屏渲染；正式包仅包含供用户启动的应用。CI 在 Windows 和 macOS 各构建一次并打包。交互式桌面验收见技术方案。

## 项目文档

- [宠物、提醒与串门的业务规则](docs/product.md)
- [技术选型、结构与验收](docs/architecture.md)
- [宠物美术资产与尺寸](docs/art.md)
