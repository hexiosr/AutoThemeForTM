# 基于[TrafficMonitor](https://github.com/zhongyang219/TrafficMonitor)开发的自动深浅色插件
固定时间或日出日落自动切换 Windows 深浅色主题。任务栏显示当前主题，点击立即切换（单击/双击/不切换可设）

![设置界面](docs/Settings.png)

## 构建

用 Visual Studio 的「使用 C++ 的桌面开发」工作负载（含 Windows SDK），然后运行：

```
build.bat
```

产物在 `bin\Release\x64\AutoTheme.dll`。

## 安装

1. 把 `AutoTheme.dll` 复制到 `plugins` 目录
2. 重启 TrafficMonitor
3. 在 TrafficMonitor 的显示设置里勾选启用「主题模式」，任务栏即可查看

## 更新

暂无内置更新功能，升级请手动替换 `plugins\AutoTheme.dll` 后重启 TrafficMonitor。

## 设置

在 TrafficMonitor 的插件列表（或任务栏窗口右键菜单）里打开「自动深浅色」设置：

- 首次安装默认为「关闭自动」，插件不会改动系统主题，也不会请求定位；选好模式并点「确定 / 应用」后才开始自动切换
- 固定时间：深色开始 / 结束时间到时、分分开调节（时 ±1 小时，分 ±5 分钟），默认 19:00 – 07:00
- 日出日落：打开「自动定位（按 IP）」开关会立即按 IP 定位并填入经纬度，关闭后可手动填写
- 关闭自动：只保留手动切换
- 任务栏交互：不切换 / 单击切换 / 双击切换
- 设置页外观：底栏可选「跟随系统 / 浅色 / 深色」，只影响设置界面本身，不改系统主题

## 说明

- 自动切换会把「应用」和「系统」的深浅色设为同值（`AppsUseLightTheme` 与 `SystemUsesLightTheme` 一起写入）；习惯于两者分开设置的用户请注意
- 手动切换后，到下一次自动切换时刻前不会被覆盖
- IP 定位只精确到城市，偏差大时请手动填写坐标
