# 吨吨水 · BigWater

轻量 Windows 10/11 桌面喝水与休息提醒。原生 C++17 / Win32 / GDI+，不依赖浏览器、.NET 或后台服务，无网络请求，不记录键盘内容。

## 使用

本次已交叉构建的文件位于 `dist/BigWater.exe`（约 296 KB，仅依赖 Windows 系统 DLL）。

运行 `BigWater.exe` 后应用常驻 **Windows 任务栏右侧通知区域（系统托盘）**，不会打开主窗口。若图标隐藏在 `^` 内，可将小鸭图标拖到通知区域。

右键托盘图标可打开设置、预览图片或退出，双击进入设置。设置与退出都需手动输入一句中文及动态四位数字，输入框禁用复制、剪切、粘贴和右键菜单。这是减少随手跳过的门槛，不是安全边界；任务管理器、系统关机仍然能正常结束应用。

首次运行默认开启当前用户登录 Windows 时启动（无需管理员权限）。请先把 EXE 放到固定位置；移动后重新运行可更新启动路径。设置中可以关闭自启动。

| 设置 | 默认值 | 行为 |
| --- | --- | --- |
| 喝水间隔 | 45 分钟 | 累计操作活动达到间隔后显示第一张图片 |
| 检测操作活动 | 开启 | 通过系统最后输入时间检测；空闲超过 2 秒暂停累计 |
| 追加提醒间隔 | 60 秒 | 提醒后仍在操作时，按上、右、下、左轮流追加到不同位置 |
| 连续休息 | 300 秒 | 键鼠连续空闲达到该值，所有正式提醒同时消失并重启周期 |
| 不透明度 | 85% | 可调 10–100%，数值越小越透明 |
| 图片尺寸 | 128 像素 | 可调 48–256 |
| 最多图片 | 12 | 可调 4–32，限制资源使用及屏幕干扰 |

关闭活动检测时按经过时间累计首次提醒，后续追加仍需检测到活动，充分休息仍会重置。短暂空闲不会清除提醒。预览图片单独在 5 秒后消失；正式提醒期间禁用预览。保存设置会清除当前提醒并重新计时。

图片显示在鼠标当前所在显示器的工作区四周，避开任务栏，不抢焦点、不拦截点击。支持 PNG / JPEG / BMP / GIF（静态帧），建议使用透明 PNG；宽高不得超过 8192。留空使用代码绘制的原创像素抱杯小鸭。多显示器配置变更时会重新布局。

配置保存在 `%LOCALAPPDATA%\BigWater\settings.ini`；启动项位于当前用户注册表 `Software\Microsoft\Windows\CurrentVersion\Run\BigWater`。卸载时先在设置中关闭自启动，退出后删除 EXE 和配置目录即可。

## 构建与测试

Windows 安装 Visual Studio 2022 的“使用 C++ 的桌面开发”和 CMake：

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\BigWater.exe
```

Release 静态链接 MSVC 运行库。GitHub Actions 会构建、运行计时测试并提供可下载的 Windows x64 EXE；需要将代码推送到 GitHub 后才会执行。

Linux 可用 `g++ -std=c++17 -Wall -Wextra tests/timer_test.cpp -o /tmp/big-water-test && /tmp/big-water-test` 验证平台无关计时逻辑。

## 资源设计与验收

每秒一次系统输入查询，无全局键盘钩子、忙循环或动画。自定义图片在加载时缩小并释放原图，所有提醒共享同一缓存，图片窗口数量有上限。实际内存随 Windows、图片解码器及提醒数量变化，需要在目标 Windows 上用任务管理器测量，未承诺固定内存数值。

Windows 人工验收步骤见 [tests/windows-checklist.md](tests/windows-checklist.md)。Linux 交叉构建不代表已完成真实 Windows 桌面验收。
