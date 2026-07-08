# TrafficMonitorPlugins

TrafficMonitorPlugins 是一组适用于 [TrafficMonitor](https://github.com/zhongyang219/TrafficMonitor) 的插件。

## 插件列表

| 插件 | 说明 |
| --- | --- |
| `VirtualCurrencyPlugin` | 显示 Binance USDT-M Futures 中 BTC、ETH、BNB、SOL 的价格。 |
| `WordCountPlugin` | 显示今日键盘按键次数。 |

## 截图

### 状态栏显示

![状态栏显示](docs/temp/导航栏.png)

### VirtualCurrencyPlugin 设置

![VirtualCurrencyPlugin 设置](docs/temp/VirtualCurrencyPlugin设置截图.png)

### WordCountPlugin 设置

![WordCountPlugin 设置](docs/temp/WordCountPlugin设置.png)

## 环境要求

- Windows
- 支持插件功能的 TrafficMonitor
- Visual Studio 2022，包含 MSVC 工具集 `v145`
- Windows 10 SDK

## 构建

使用 MSBuild 构建 Release DLL：

```powershell
msbuild VirtualCurrencyPlugin\VirtualCurrencyPlugin.vcxproj /p:Configuration=Release /p:Platform=Win32
msbuild VirtualCurrencyPlugin\VirtualCurrencyPlugin.vcxproj /p:Configuration=Release /p:Platform=x64
msbuild WordCountPlugin\WordCountPlugin.vcxproj /p:Configuration=Release /p:Platform=Win32
msbuild WordCountPlugin\WordCountPlugin.vcxproj /p:Configuration=Release /p:Platform=x64
```

## 安装

下载与 TrafficMonitor 架构匹配的 DLL 包，然后将插件 DLL 解压到 TrafficMonitor 的 `plugins` 目录。

如果需要自定义 `VirtualCurrencyPlugin` 的网络、日志或显示配置，请将 `VirtualCurrencyPlugin.ini.example` 复制到 DLL 同目录，并重命名为 `VirtualCurrencyPlugin.ini`。

## VirtualCurrencyPlugin 配置

默认情况下，`VirtualCurrencyPlugin` 会直连请求 Binance：

```ini
[network]
mode=direct
refresh_interval_seconds=5
```

签名代理模式是可选功能。如果启用，请配置你自己的 HTTPS 代理地址、Key ID 和共享密钥：

```ini
[network]
mode=signed_proxy
proxy_base_url=https://example.com
key_id=your-key-id
secret=replace-with-your-own-secret
```

不要提交包含真实密钥的 `VirtualCurrencyPlugin.ini`。

## 许可证

本项目使用 MIT License。`PluginInterface.h` 是 TrafficMonitor 插件接口文件，保留其原始版权声明。
