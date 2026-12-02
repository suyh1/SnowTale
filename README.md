# SnowTale for Windows

SnowTale 让主显示器上的窗沿随节令变化：清明的雨滴沿窗口汇流，端午的龙舟送来粽子，到了圣诞节，雪花会在窗口和任务栏上堆起来。动画层允许鼠标穿透，照常点击桌面、输入文字或拖动窗口即可。

## 下载与启动

适用于 **Windows 10（1607 及以上）和 Windows 11 的 x64 设备**。在 [Windows 版本下载页](https://github.com/suyh1/SnowTale/releases?q=win64-v) 打开带有 `win64-v` 标签的版本，展开 **Assets**，任选一种发行包。

| 发行包 | 使用方式 |
| --- | --- |
| 安装版 `SnowTale-<版本>-win-x64-setup.exe` | 首次安装时点击「浏览」选择当前用户可写的目录，例如 `D:\应用\SnowTale`。安装后可从开始菜单启动，覆盖升级会沿用原目录。 |
| 便携版 `SnowTale-<版本>-win-x64-portable.zip` | 完整解压，保留 `data` 文件夹与 `SnowTale.exe` 的相对位置，再双击程序。 |

从 Windows 版 1.3.0 起，两种发行包都将偏好保存在程序旁的 `data\settings.ini`，内置音乐和屏保背景也在 `data` 中。旧安装版覆盖升级时会自动迁移已有偏好。

单击任务栏通知区域的 **SnowTale 图标** 打开设置，右击可打开快捷菜单。找不到图标时，展开时钟旁的隐藏图标。Windows 版 1.4 的设置窗口支持鼠标、触摸和键盘。在「主题」页选择「节日」，点开「端午节」的场景卡并应用，再从「巡游」召唤端午龙舟。「全部主题」抽屉可以拖动调高，天气页可以沿曲线选择飘落数量。修改即时保存，关闭设置后桌面动画继续运行。

## 节日、节气与圣诞场景

首次使用时，「跟随本地日期」默认开启。遇到节日会优先显示节日场景，平日则沿用最近进入的节气。内置离线历表覆盖 2020–2050 年。你也可以在「桌面主题」里手动选定场景，下次启动时会记住选择。

- **国内节日与二十四节气**各有对应的天气、伙伴和巡游。雨滴在窗沿相遇时会汇成水珠滴落，花瓣和落叶则能堆积。用鼠标扫过堆积物可以滚出信物，凑齐三个可合成当季摆件。
- **桌面伙伴**各有自己的活动方式。春燕和喜鹊会飞过桌面，在露出的窗口上沿停栖。锦鲤会在桌面下方的浅池里游动，拖动时可引它转向。熊猫会歇脚啃竹，圣诞企鹅会抬鳍整理耳罩。把光标停在身边可以打招呼，轻点可抛出当季信物或雪球。
- **圣诞节**可以调节雪量、风向和积雪厚度。缓慢拖动窗口，积雪会跟着走，快速晃动则会把雪甩落。横扫积雪滚出雪球，把三个雪球聚在一起就能堆出雪人。「铲雪车 → 立即出车」可随时清扫。
- **音乐与屏保**随主题切换。节日和节气有四季小调与山水屏保，圣诞场景有五首圣诞配乐与木屋屏保。也可播放本地 MP3 或 WAV，设置空闲多久后显示屏保。移动鼠标或按键即可回到桌面。

## 看视频与日常使用

- 「避开视频画面」默认开启。识别到播放器画面后，动画会避开视频，旁边的网页仍可飘雪。部分自绘播放器可能无法识别。想在全屏播放或游戏时隐藏整个动画层，可开启「全屏应用时隐藏」。
- 「省电模式」将绘制帧率从约 30 帧/秒降至约 15 帧/秒。「暂停桌面动画」可以暂时收起动画，之后从同一菜单恢复。
- 「登录时启动」默认关闭，可在托盘菜单开启。使用安装版时，可在 Windows 设置的「应用」中找到 SnowTale 并卸载。

## 从源码运行

安装 Visual Studio 2022 的「使用 C++ 的桌面开发」工作负载、Windows SDK 和 CMake，在仓库根目录打开 PowerShell，执行以下命令。安装步骤会把程序、音乐和屏保素材放到同一目录。

```powershell
cmake -S windows -B build-win -G "Visual Studio 17 2022" -A x64
cmake --build build-win --config Release
cmake --install build-win --config Release --prefix build-win/stage
.\build-win\stage\SnowTale.exe
```

自检命令、安装器打包步骤和卸载清理范围见 [Windows 详细说明](windows/README.md)。

## 许可与鸣谢

本仓库 fork 自 [zeyu-snowtale/SnowTale](https://github.com/zeyu-snowtale/SnowTale)，源码采用 [MIT 许可证](LICENSE)。桌面飘雪与积雪互动的灵感来自 [WINTER_IS_COMING](https://github.com/yike-shi/WINTER_IS_COMING)。

五首内置圣诞配乐由 Kevin MacLeod 创作，按 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 分发。完整曲目与署名见 [LICENSE](LICENSE)，Windows 版使用的无障碍接口声明见 [IAccessible2 许可](windows/IAccessible2-LICENSE.txt)。
