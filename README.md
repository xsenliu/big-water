# 吨吨水 · BigWater

**在 Windows 桌面养一只提醒你喝水的小鸭。** 它平时住在系统托盘，到点就出现在屏幕边缘。你可以继续打字、点击，也可以起身接杯水。

![吨吨水连续提醒 6 次后的模拟桌面，6 只抱杯小鸭分布在屏幕四周](docs/bigwater.png)

### 小鸭什么时候出现？

- **用电脑 45 分钟**，第一只小鸭出现。读文档、看视频、停下来想一想，这些时间都算在内。
- **继续用键鼠**，每隔 60 秒再来一只，依次出现在屏幕上、右、下、左四边。图片不会抢焦点，鼠标可以直接点到下方的窗口。
- **连续 5 分钟不碰键鼠**，所有小鸭消失，计时清零。下次操作时开始新一轮。即使还没到首次提醒时间，休息满 5 分钟也会重置。

以上是默认设置。程序只查询 Windows 的最后输入时间，不记录输入内容，也不发起网络请求。

## 如何运行

1. 在 Windows 10/11 x64 上，登录 GitHub，打开 [构建记录](https://github.com/xsenliu/big-water/actions/workflows/build.yml)，选择最近一次成功的构建，在 **Artifacts** 下载 `BigWater-windows-x64`。也可以按下方说明自行编译。
2. 将 `BigWater.exe` 解压到固定目录并双击。首次运行默认开启当前用户登录自启动，无需管理员权限。
3. 在任务栏右侧通知区域找到小鸭图标（可能收在 `^` 中），右键选择预览即可查看 5 秒效果。双击图标进入设置。

设置与退出都需手动输入一句中文及动态四位数字，输入框禁用复制、剪切、粘贴和右键菜单。这样可以减少随手跳过提醒的情况。任务管理器和系统关机仍能正常结束应用。

## 自定义提醒

| 设置 | 默认值 | 行为 |
| --- | --- | --- |
| 喝水间隔 | 45 分钟 | 达到间隔后显示第一张图片 |
| 追加提醒间隔 | 60 秒 | 提醒后仍在操作时，按上、右、下、左轮流追加到不同位置 |
| 连续休息 | 300 秒 | 键鼠连续空闲达到该值，所有正式提醒同时消失并重启周期 |
| 不透明度 | 85% | 可调 10–100%，数值越小越透明 |
| 图片尺寸 | 128 像素 | 可调 48–256 |
| 最多图片 | 12 | 可调 4–32，限制资源使用及屏幕干扰 |

保存设置会清除当前提醒并重新计时。正式提醒期间禁用预览。

图片显示在鼠标当前所在显示器的工作区四周，避开任务栏，不抢焦点、不拦截点击。支持 PNG / JPEG / BMP / GIF（静态帧），建议使用透明 PNG；宽高不得超过 8192。留空使用代码绘制的原创像素抱杯小鸭。多显示器配置变更时会重新布局。

配置保存在 `%LOCALAPPDATA%\BigWater\settings.ini`；启动项位于当前用户注册表 `Software\Microsoft\Windows\CurrentVersion\Run\BigWater`。卸载时先在设置中关闭自启动，退出后删除 EXE 和配置目录即可。

## 构建与测试

在 Windows 上安装 Visual Studio 2022 的“使用 C++ 的桌面开发”工作负载和 CMake，然后在项目根目录运行以下命令。

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\BigWater.exe
```

Release 静态链接 MSVC 运行库。推送代码或创建拉取请求时，GitHub Actions 会自动构建 Windows x64 版本并运行计时测试。

Linux 可用 `g++ -std=c++17 -Wall -Wextra tests/timer_test.cpp -o /tmp/big-water-test && /tmp/big-water-test` 验证平台无关计时逻辑。

## 资源设计与验收

每秒一次系统输入查询，无全局键盘钩子、忙循环或动画。自定义图片在加载时缩小并释放原图，所有提醒共享同一缓存，图片窗口数量有上限。实际内存随 Windows、图片解码器及提醒数量变化，需要在目标 Windows 上用任务管理器测量，未承诺固定内存数值。

Windows 人工验收步骤见 [tests/windows-checklist.md](tests/windows-checklist.md)。Linux 交叉构建不代表已完成真实 Windows 桌面验收。
