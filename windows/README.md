# SnowTale for Windows x64

在 Windows 10（1607 及以上）或 Windows 11 的主显示器上运行。从 GitHub Releases 下载 `SnowTale-<版本>-win-x64-setup.exe`，双击后按向导安装。安装范围为当前用户，无需管理员权限。可用同一版本或新版安装器覆盖安装。

从开始菜单打开 SnowTale，单击或右击通知区域的 SnowTale 图标打开控制菜单。图标也可能位于任务栏的隐藏图标区。飘雪层允许鼠标穿透，其他窗口可照常操作。

- **天气与积雪**　可调节雪量、雪花大小、风向和积雪厚度。积雪落在可见窗口的顶边、任务栏顶边和地面。
- **雪球与伙伴**　用鼠标横扫积雪可以滚出雪球。按住左键可拖动、抛出雪球和伙伴。将三个雪球滚到一起可以堆出雪人。六种伙伴可分别设置 0–3 只，会沿窗口边缘架梯攀爬，高抛后撑开降落伞。轻点伙伴会发射一颗雪球。
- **圣诞装饰**　可切换树和彩灯，选择四种彩灯配色与铲雪车涂装，立即出动铲雪车或召唤会撒礼物的驯鹿雪橇。树会随礼物逐渐长高，挂满后抖落礼盒。铲雪车可定时出动，也会在底部积雪将满时清扫。
- **音乐与木屋屏保**　内置五首圣诞配乐，也可在当前会话播放自己的 MP3 / WAV 文件。木屋场景可手动打开或在空闲时显示，移动鼠标或按键即可返回桌面。
- **省电与暂停**　默认以约 30 帧/秒绘制，省电模式约 15 帧/秒、最多 140 片雪花。暂停和全屏避让会隐藏桌面层并停止绘制。

## 卸载

在 Windows「设置 → 应用 → 已安装的应用」（Windows 10 为「应用和功能」）中选择 SnowTale 并卸载。卸载器会先退出运行中的已安装副本，再清理安装文件、开始菜单快捷方式、卸载登记、`HKCU\Software\SnowTale.Win64` 设置，以及由此副本创建的登录启动项。登录启动默认关闭。程序只读取所选的本地音乐。用户自行添加到安装目录的文件会保留。

木屋屏保只在 SnowTale 进程内运行。Windows 的壁纸、系统屏保和电源方案均沿用用户原有设置。Windows 自行维护的运行历史、事件日志以及用户下载的安装器由系统或用户管理。

## 从源码构建

在配备 Visual Studio 2022 C++ 桌面开发组件、Windows SDK 和 CMake 的 x64 Windows 上，从仓库根目录运行以下命令。

```powershell
cmake -S windows -B build-win -A x64
cmake --build build-win --config Release
cmake --install build-win --config Release --prefix build-win/stage
$p = Start-Process .\build-win\stage\SnowTale.exe --self-test -Wait -PassThru
$p.ExitCode
```

安装 Inno Setup 6 后，用 ISCC 编译 `windows\SnowTale.iss` 即可在 `build-win\dist` 生成安装器。推送到 `win` 会触发 Actions 编译、安装和卸载测试；从该分支推送 `win64-v主.次.修订` 标签会在测试通过后发布带 SHA-256 校验文件的 GitHub Release。

## 素材署名

SnowTale 源码使用 MIT 许可证，详见随附的 LICENSE。内置曲目 We Wish You a Merry Christmas、Jingle Bells、Deck the Halls B、Silent Night、Dance of the Sugar Plum Fairies 由 Kevin MacLeod 创作，按 CC BY 4.0 原样分发。[作者网站](https://incompetech.com/) · [音乐许可](https://creativecommons.org/licenses/by/4.0/)
