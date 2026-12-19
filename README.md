# 栞 Shiori

用手柄读 Galgame。推进对白、回看上一句、切换游戏预设，手都不用离开摇杆。

[下载 Windows x64 版](https://github.com/naruto6670/Shiori/releases/latest) · [小屋介绍页](https://acg.15674672.xyz/shiori) · [预设和轮盘使用说明](轮盘使用说明.md)

![栞的设置窗口与手柄键位](docs/settings.png)

## 第一局

1. 准备 Windows 10 / 11 x64 和支持 XInput 的手柄。解压 Shiori-win-x64.zip 到可写目录，运行 Shiori.exe，打开系统托盘里的栞。
2. 默认「全程开启」，在桌面也会发送键鼠输入。建议先选「自动避让」，添加游戏目录或程序并保存。截图默认写入 `D:\jietu`，请换成自己的可写目录。
3. 回到游戏里试按 A。如果回车不能推进，按住 LB，用十字键左右翻到「左键推进」，松开 LB。栞按游戏程序的完整路径记住选择。按 Back + Start 暂停映射。

## 常用操作

| 手柄 | 「回车推进」预设下的操作 |
| --- | --- |
| A / B / Start | 回车推进 / Esc 返回 / 鼠标右键打开菜单 |
| X / Y | 按住 Ctrl 快进 / 空格隐藏或恢复对话框 |
| 左摇杆 / LT / 按下左摇杆 | 移动鼠标 / 降低速度 / 左键单击 |
| 十字键 / 右摇杆上下 | 方向键 / 滚动查看历史 |
| RT | 左键点击，按住连点 |
| LB / 按下右摇杆 | 语音重播 / 自动播放，按游戏设置快捷键 |
| RB | 短按截图，可为长按启用隐藏对话框、截图、恢复的连续操作 |
| Back + Y / Back + B | 按住 0.6 秒快存 / 1 秒快读，需先配置对应快捷键 |

![轮盘和游戏预设预览](docs/wheel.png)

长按 LB 唤出轮盘，用任一摇杆选方向，松开 LB 执行。摇杆回中或按 B 取消。游戏没有快捷键时，可以用 X 记住对应按钮的位置。界面布局变化后请先验证位置，尤其是读档和存档。

程序在同目录的 config.json 保存本机设置、游戏路径和按钮位置。反馈问题时请先移除个人信息。仓库提供 [示例配置](config.example.json)。

## 从源码构建

安装 Visual Studio 2022 的 C++ 桌面开发工具、Windows SDK、CMake 3.21+ 和 Ninja。在 x64 Native Tools Command Prompt 进入项目目录后运行以下命令。

```bat
cmake --preset ninja-release
cmake --build --preset ninja-release
ctest --preset ninja-release
```

程序位于 `build\release\Shiori.exe`。为兼容旧快捷方式，构建时也会生成同一程序的 GalPad.exe 副本，只需启动其中一个。

## 许可

[MIT License](LICENSE) © 2026 naruto6670
