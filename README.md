<p align="center">
  <img src="assets/banner.svg" width="100%" alt="Lumen Glass · Windows 11 显示器控制器">
</p>

<p align="center"><strong>鼠标停在托盘的小太阳上，滚动调亮度。单击选屏、调色，或切换这块屏幕的 HDR。</strong></p>
<p align="center">
  <a href="https://github.com/Panda-995/Lumen-Glass/releases/latest/download/Lumen.exe"><strong>下载 Lumen.exe</strong></a>
  &nbsp; · &nbsp;
  <a href="https://github.com/Panda-995/Lumen-Glass/releases/latest">便携包与校验值</a>
  &nbsp; · &nbsp;
  <a href="#latest-changes">最近更新</a>
  &nbsp; · &nbsp;
  <a href="#compatibility">兼容性</a>
  &nbsp; · &nbsp;
  <a href="#build">从源码构建</a>
</p>
<p align="center"><sub>v3.0.1 &nbsp; · &nbsp; 87 KiB &nbsp; · &nbsp; Windows 11 x64 &nbsp; · &nbsp; 单文件免安装 &nbsp; · &nbsp; 原生 C++ &nbsp; · &nbsp; MIT</sub></p>

<p align="center">
  <img src="assets/main.png" width="44%" alt="主窗口，含亮度、对比度、HDR 和登录启动开关">
  &nbsp;&nbsp;
  <img src="assets/tray.png" width="38%" alt="单击托盘太阳后打开的半透明快捷面板">
</p>

<a id="latest-changes"></a>

## 最近更新 · v3.0.1

- **选屏时看一眼边框。** 在主窗口或托盘快捷面板点显示器名称并选中一块屏，只有目标屏的四边会亮起一圈蓝色柔光，约 0.8 秒后淡出。选同一块屏会再亮一次；只接一块屏时，点名称即可。
- **只提示，不改设置。** 提示不会抢焦点、挡鼠标或修改亮度与 HDR。Windows 关闭动画效果时改为短暂静态边框；复制模式下无法逐屏定位，因此不显示提示。
- 在 `--preview` 模式下，两个模拟设备都在面板所在的屏幕演示。用 `Lumen.exe --preview --quit` 退出预览。

[完整更新记录](CHANGELOG.md)

## 第一次使用

1. 下载 [Lumen.exe](https://github.com/Panda-995/Lumen-Glass/releases/latest/download/Lumen.exe)，放到准备长期使用的目录，双击运行。若正在使用旧版 Lumen，请先从托盘退出旧版。
2. 打开显示器自身菜单中的 **DDC/CI**。点击面板顶部的显示器名称选屏，再拖动亮度条。从低亮度到高亮度，卡片里的月夜会逐渐变成晨光和晴空。
3. 关闭窗口后，Lumen Glass 留在系统托盘。单击太阳打开快捷面板，右键可退出。开启 **登录时自动启动** 后，下次登录会直接进入托盘。

多屏用户可以用分辨率、刷新率和 DP / HDMI 接口区分设备。显示器通过 DDC/CI 接收硬件调节指令。HDR 则由 Windows 逐屏控制，即使 DDC/CI 通信失败，支持 HDR 的屏幕也能保留独立开关。

## 3.0 新增显示器信息

点击主窗口或快捷面板的 **ⓘ**，查看当前显示器的设备标识、面板尺寸、EDID 年份、输出色深和 HDR 状态。下方列出 DDC/CI 通信状态、实际读数及写入验证结果。

<p align="center">
  <img src="assets/info.png" width="41%" alt="27U8A Pro 的设备信息、11 项有效读数和 3 项未声明能力">
  &nbsp;&nbsp;
  <img src="assets/levels.png" width="41%" alt="红、绿、蓝三路黑电平独立调节">
</p>

**能读到和能调节是两个不同的结果。** 以 27U8A Pro 为例，设备声明支持音量，实测读取失败，面板会隐藏音量。三路 RGB 黑电平没有列在能力表里，实际读写都有效，因此在「更多调节」里有独立入口。检测过程不会试写显示器。

## 更多调节

<p align="center">
  <img src="assets/rgb.png" width="41%" alt="色温、自定义 RGB、黑电平和输入源选择">
  &nbsp;&nbsp;
  <img src="assets/hdr-only.png" width="41%" alt="DDC/CI 通信失败时仍可使用 HDR 开关和重试按钮">
</p>

| 想做什么 | 在哪里操作 |
| --- | --- |
| 在托盘调亮度 | 悬停太阳图标并滚动，按住 <kbd>Shift</kbd> 加快 5 倍。折叠时先展开隐藏图标，滚轮作用于当前选屏 |
| 微调亮度、对比度 | 鼠标悬停在滑条上滚动，或用 <kbd>Tab</kbd> 选中后按 <kbd>←</kbd> / <kbd>→</kbd> |
| 调整色温和 RGB | 打开 **更多调节**。若预设色温锁定了三色增益，可在支持的型号上选择 **启用 RGB 调节** |
| 调整暗部色偏 | 进入 **更多调节 → RGB 黑电平**。这里是暗部偏移，RGB 增益在单独的色温选项中 |
| 音量、静音、锐度、饱和度、色调或图像模式 | 只有能读取有效值时才会出现，对应的是显示器自身的功能 |
| 切换输入源、关闭显示器 | 在 **更多调节** 中选择并确认。切回信号源或唤醒屏幕可能需要实体按键 |
| 返回、收起面板 | 按 <kbd>Esc</kbd>。快捷面板也会在点击其他位置时收起 |

<a id="compatibility"></a>

## 这块屏能调什么？

打开面板时先读常用项，进入详情后再查询更多能力。亮度和对比度可回退到 Windows 高级监视器接口。Lumen Glass 会核对显示器报告的能力、可选值和实际读数。拖动时，同一块屏幕的同一项只保留最新待写值。若调节后多次回读仍与目标值不同，相关滑条会标为 **当前只读**。切换屏幕模式后，点击右上角刷新即可重试。

| 实测设备与连接 | 本次测试结果 |
| --- | --- |
| 27U8A Pro · DisplayPort | 共 11 项读数，含亮度、对比度、色温、RGB 增益与黑电平、输入源及电源状态。滚轮亮度、对比度和三路黑电平均通过逐档写入与恢复测试 |
| ARZOPA · HDMI | 当前连接下 DDC/CI 发送失败（`0xC0262582`）。可重试，Windows 仍报告支持 HDR |

这些结果只代表测试时的连接和显示模式。两块屏的 HDR 能力均已实机读取，开关逻辑通过了模拟测试，尚未在这两块屏上实际切换 HDR。

本地读取 EDID 时会检查基本块校验和。设备提供序列号时，应用在内存中使用摘要辅助匹配同型号屏幕。面板不展示序列号，也不把 EDID 写入文件。设备信息不足或匹配不唯一时，托盘滚轮会暂停，打开面板重新选屏即可。

<details>
<summary><strong>看不到控件，或拖动后数值回退？</strong></summary>

- **DDC/CI 通信失败**　确认显示器已启用 DDC/CI。若使用扩展坞、KVM 或转接器，可尝试直连后点击 **重试**。
- **RGB 增益不可调**　27U8A Pro 的固定色温会限制 RGB。切到自定义模式后，该型号仍会报告上限 100，但实际返回 8 位增益。Lumen Glass 用设备标识匹配这一特例，按 0–255 显示和写入。
- **复制显示**　当 Windows 无法把逻辑屏幕唯一匹配到物理显示器时，应用会暂停该路径上的 DDC 写入，避免调错屏幕。
- **透明效果不明显**　检查 Windows 的透明效果和高对比度设置。系统关闭透明效果时，面板使用不透明背景。

</details>

## 托盘常驻开销

v3.0.0 的单文件程序为 **85 KiB（87,040 字节）**。仅在鼠标进入太阳图标时临时监听滚轮，移开即释放。面板收起后释放绘图缓存和玻璃边缘图层，停止动效，也不持续轮询显示器。

| Windows 11 x64 单机采样 | 私有内存 | 工作集 |
| --- | ---: | ---: |
| 后台启动约 1 秒后 | 1.89 MiB | 10.09 MiB |
| 打开主窗口和托盘面板后收起 | 2.59 MiB | 15.74 MiB |

收起后连续采样 15 秒，系统记录的进程 CPU 时间增量为 0 ms。模拟设备连续开合 1,000 次，进程的 GDI 对象计数从 7 到 7。实际占用会随系统环境、驱动和操作变化。

<details>
<summary><strong>命令行参数</strong></summary>

| 参数 | 操作 |
| --- | --- |
| `--show` | 打开主窗口 |
| `--quick` | 展开或收起快捷面板 |
| `--hide` | 收起窗口，保留托盘 |
| `--background` | 仅启动托盘 |
| `--quit` | 退出当前实例 |
| `--preview` | 使用模拟显示器预览界面，不操作硬件 |

</details>

<a id="build"></a>

## 从源码构建

在 Windows 11 x64 上安装 [w64devkit](https://github.com/skeeto/w64devkit)，将其 `bin` 目录加入 `PATH`。本次构建使用 GCC 16.2.0。较旧的 MinGW-w64 头文件可能缺少新版 HDR 接口。

```powershell
git clone https://github.com/Panda-995/Lumen-Glass.git
Set-Location Lumen-Glass
.\build.cmd
.\tests\run.cmd
.\dist\Lumen.exe --preview
```

默认测试覆盖 EDID 校验、同型号匹配、VCP 解析、滚轮累积、写入合并、模拟 HDR 切换、100%–200% 缩放和重复开合。运行 `.\tests\run.cmd --stress` 可在模拟设备上测试 1,000 次面板绘图资源的创建与释放。运行 `.\tests\run.cmd --pulse` 可在模拟模式下测试主窗口和托盘的选屏、重选与提示清理，测试时会在面板所在屏幕上显示边缘提示。测试代码中的 `--detect` 针对上表的双屏组合。两个 `--verify-*` 参数会实际写入显示器，仅在设备和初始状态符合测试条件时使用。

## 来源与许可

本项目基于 [iosvcnm/lumen](https://github.com/iosvcnm/lumen) 1.4.3 进行独立重构，沿用 [MIT 许可证](LICENSE)。界面设计参考 Apple 的 [Liquid Glass 材质指南](https://developer.apple.com/design/human-interface-guidelines/materials)，显示控制使用 Windows 的 [DDC/CI 接口](https://learn.microsoft.com/en-us/windows/win32/monitor/using-the-low-level-monitor-configuration-functions)和[显示配置接口](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ne-wingdi-displayconfig_device_info_type)。可查阅 [VCP 功能码参考](https://www.ddcutil.com/vcpinfo_output/)与 [Windows 通知区域文档](https://learn.microsoft.com/en-us/windows/win32/shell/notification-area)。
