# WiFi管理器组件

这是一个为小智ESP32项目设计的统一WiFi连接和配网管理组件，提供了完整的WiFi管理功能。

## 功能特性

### 核心功能
- **WiFi连接管理**: 支持自动连接、手动连接、断开连接
- **网络扫描**: 自动扫描可用WiFi网络
- **网络存储**: 自动保存和管理已连接的网络
- **配网模式**: 提供AP+Web配网功能
- **SmartConfig**: 支持ESP-Touch配网
- **状态管理**: 完整的WiFi状态跟踪和事件回调
- **统计信息**: 详细的连接统计和性能监控

### 高级功能
- **BSSID记忆**: 记住特定接入点，提高连接速度
- **功率管理**: 支持省电模式和发射功率控制
- **JSON接口**: 提供JSON格式的状态和配置接口
- **多语言支持**: 支持中英文界面
- **安全性**: 密码加密存储，安全的配网流程

## 文件结构

```
wifi_manager/
├── wifi_manager.h              # 头文件，定义接口和数据结构
├── wifi_manager.cc             # 主要实现文件
├── wifi_manager_impl.cc        # 内部方法和事件处理实现
├── example_usage.cc            # 使用示例
├── CMakeLists.txt              # 组件构建配置
└── assets/
    ├── wifi_config.html         # WiFi配置页面
    └── success.html             # 配置成功页面
```

## 快速开始

### 1. 基本使用

```cpp
#include "wifi_manager.h"

using namespace xiaozhi;

// 获取WiFi管理器实例
WifiManager& wifi = WifiManager::GetInstance();

// 配置WiFi管理器
WifiConfig config;
config.device_name_prefix = "XiaoZhi";
config.auto_reconnect = true;

// 初始化和启动
wifi.Initialize(config);
wifi.Start();

// 连接到网络
wifi.ConnectToNetwork("YourSSID", "YourPassword");
```

### 2. 设置回调函数

```cpp
// WiFi状态变化回调
void wifi_event_callback(WifiState state, const std::string& info) {
    switch (state) {
        case WifiState::CONNECTED:
            ESP_LOGI("WiFi", "已连接: %s", info.c_str());
            break;
        case WifiState::DISCONNECTED:
            ESP_LOGI("WiFi", "已断开: %s", info.c_str());
            break;
        // ... 其他状态
    }
}

// 设置回调
wifi.SetEventCallback(wifi_event_callback);
```

### 3. 配网模式

```cpp
// 启动配网模式
if (wifi.StartConfigMode()) {
    ESP_LOGI("WiFi", "配网SSID: %s", wifi.GetConfigModeSSID().c_str());
    ESP_LOGI("WiFi", "配网URL: %s", wifi.GetConfigModeURL().c_str());
    
    // 用户可以连接到配网SSID，然后访问配网URL进行配置
    
    // 60秒后停止配网模式
    vTaskDelay(pdMS_TO_TICKS(60000));
    wifi.StopConfigMode();
}
```

### 4. SmartConfig配网

```cpp
// 启动SmartConfig
if (wifi.StartSmartConfig()) {
    ESP_LOGI("WiFi", "SmartConfig已启动，请使用手机APP进行配网");
    
    // 等待配网完成
    while (wifi.IsSmartConfigRunning() && !wifi.IsConnected()) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    
    wifi.StopSmartConfig();
}
```

## API参考

### 核心方法

#### 初始化和控制
- `Initialize(const WifiConfig& config)` - 初始化WiFi管理器
- `Deinitialize()` - 反初始化
- `Start()` - 启动WiFi管理器
- `Stop()` - 停止WiFi管理器

#### 连接管理
- `ConnectToNetwork(ssid, password)` - 连接到指定网络
- `ConnectToSavedNetwork()` - 连接到已保存的网络
- `Disconnect()` - 断开当前连接
- `IsConnected()` - 检查是否已连接
- `WaitForConnection(timeout)` - 等待连接完成

#### 配网功能
- `StartConfigMode()` - 启动配网模式
- `StopConfigMode()` - 停止配网模式
- `IsInConfigMode()` - 检查是否在配网模式
- `GetConfigModeSSID()` - 获取配网SSID
- `GetConfigModeURL()` - 获取配网URL

#### SmartConfig
- `StartSmartConfig()` - 启动SmartConfig
- `StopSmartConfig()` - 停止SmartConfig
- `IsSmartConfigRunning()` - 检查SmartConfig状态

#### 网络扫描
- `StartScan()` - 开始扫描
- `StopScan()` - 停止扫描
- `GetScannedNetworks()` - 获取扫描结果

#### 网络管理
- `SaveNetwork(ssid, password)` - 保存网络
- `RemoveNetwork(ssid)` - 删除网络
- `ClearAllNetworks()` - 清空所有网络
- `GetSavedNetworks()` - 获取已保存网络
- `SetDefaultNetwork(ssid)` - 设置默认网络

#### 状态查询
- `GetState()` - 获取当前状态
- `GetConnectedSSID()` - 获取连接的SSID
- `GetIPAddress()` - 获取IP地址
- `GetRSSI()` - 获取信号强度
- `GetChannel()` - 获取信道
- `GetMACAddress()` - 获取MAC地址

#### 配置管理
- `SetConfig(config)` - 设置配置
- `GetConfig()` - 获取配置
- `SetPowerSaveMode(enabled)` - 设置省电模式
- `SetMaxTxPower(power)` - 设置最大发射功率

#### 回调设置
- `SetEventCallback(callback)` - 设置状态事件回调
- `SetScanCallback(callback)` - 设置扫描结果回调
- `SetConnectCallback(callback)` - 设置连接结果回调

#### 统计信息
- `GetStats()` - 获取统计信息
- `ResetStats()` - 重置统计信息

#### JSON接口
- `GetStatusJSON()` - 获取状态JSON
- `GetNetworksJSON()` - 获取网络JSON
- `GetConfigJSON()` - 获取配置JSON
- `SetConfigFromJSON(json)` - 从JSON设置配置

### 数据结构

#### WifiState 枚举
```cpp
enum class WifiState {
    IDLE,           // 空闲状态
    SCANNING,       // 扫描中
    CONNECTING,     // 连接中
    CONNECTED,      // 已连接
    DISCONNECTED,   // 已断开
    CONFIG_MODE,    // 配网模式
    SMARTCONFIG,    // SmartConfig模式
    ERROR           // 错误状态
};
```

#### WifiConfig 结构
```cpp
struct WifiConfig {
    std::string device_name_prefix = "XiaoZhi";  // 设备名前缀
    std::string language = "zh-CN";              // 语言设置
    uint8_t max_retry_count = 3;                 // 最大重试次数
    uint32_t scan_interval_ms = 30000;           // 扫描间隔(毫秒)
    uint32_t connect_timeout_ms = 10000;         // 连接超时(毫秒)
    bool auto_reconnect = true;                  // 自动重连
    bool remember_bssid = true;                  // 记住BSSID
    int8_t max_tx_power = 78;                    // 最大发射功率
    bool enable_power_save = false;              // 启用省电模式
};
```

#### WifiNetworkInfo 结构
```cpp
struct WifiNetworkInfo {
    std::string ssid;                    // 网络名称
    std::string password;                // 密码
    int8_t rssi = 0;                    // 信号强度
    uint8_t channel = 0;                // 信道
    wifi_auth_mode_t auth_mode = WIFI_AUTH_OPEN;  // 认证模式
    uint8_t bssid[6] = {0};             // BSSID
    bool is_saved = false;              // 是否已保存
};
```

#### WifiStats 结构
```cpp
struct WifiStats {
    uint32_t total_connections = 0;      // 总连接次数
    uint32_t successful_connections = 0; // 成功连接次数
    uint32_t failed_connections = 0;     // 失败连接次数
    uint32_t disconnections = 0;         // 断开次数
    uint32_t scan_count = 0;            // 扫描次数
    uint32_t config_mode_count = 0;     // 配网模式次数
    uint32_t smartconfig_count = 0;     // SmartConfig次数
    uint64_t total_connected_time = 0;  // 总连接时间
    uint64_t last_connected_time = 0;   // 最后连接时间
};
```

## 配网页面

WiFi管理器提供了现代化的Web配网界面，包括：

### 功能特性
- 响应式设计，支持手机和电脑
- 实时显示设备信息（设备名、MAC地址、IP地址）
- 自动扫描和显示可用WiFi网络
- 显示网络信息（SSID、信道、加密方式、信号强度）
- 区分已保存和新网络
- 一键连接功能
- 实时连接状态更新
- 连接成功页面

### 使用流程
1. 设备启动配网模式
2. 用户连接到设备的WiFi热点
3. 浏览器访问 http://192.168.4.1
4. 选择要连接的WiFi网络
5. 输入密码并连接
6. 显示连接结果

## 集成到项目

### 1. 添加到CMakeLists.txt

在主项目的CMakeLists.txt中添加：

```cmake
# 添加WiFi管理器源文件
set(SOURCES
    # ... 其他源文件
    wifi_manager/wifi_manager.cc
    wifi_manager/wifi_manager_impl.cc
)

# 添加包含目录
set(INCLUDE_DIRS
    # ... 其他包含目录
    wifi_manager
)

# 添加HTML资源文件
set(WIFI_MANAGER_HTML_FILES
    wifi_manager/assets/wifi_config.html
    wifi_manager/assets/success.html
)

# 注册组件
idf_component_register(
    SRCS ${SOURCES}
    INCLUDE_DIRS ${INCLUDE_DIRS}
    EMBED_FILES ${WIFI_MANAGER_HTML_FILES}
    # ... 其他配置
)
```

### 2. 依赖组件

确保项目依赖以下组件：
- esp_wifi
- esp_netif
- esp_event
- esp_http_server
- nvs_flash
- freertos
- cjson
- esp_timer
- lwip

## 注意事项

### 安全性
- 密码在NVS中加密存储
- 配网页面使用HTTPS（如果配置）
- 支持WPA2/WPA3加密

### 性能优化
- 使用BSSID记忆提高连接速度
- 智能扫描间隔调整
- 省电模式支持

### 内存使用
- 使用单例模式减少内存占用
- 智能网络列表管理
- 及时释放临时资源

### 错误处理
- 完整的错误状态跟踪
- 自动重连机制
- 详细的日志输出

## 示例代码

详细的使用示例请参考 `example_usage.cc` 文件，包含：
- 基本使用示例
- 手动连接示例
- 配网模式示例
- SmartConfig示例
- 网络管理示例
- 统计信息示例
- JSON接口示例

## 故障排除

### 常见问题

1. **初始化失败**
   - 检查NVS分区是否正确配置
   - 确保所有依赖组件已正确链接

2. **连接失败**
   - 检查SSID和密码是否正确
   - 确认网络信号强度足够
   - 检查网络加密方式是否支持

3. **配网模式无法访问**
   - 确认设备AP模式已启动
   - 检查IP地址配置（默认192.168.4.1）
   - 确认防火墙设置

4. **SmartConfig失败**
   - 确保手机和设备在同一频段（2.4GHz）
   - 检查SmartConfig APP版本
   - 确认网络环境稳定

### 调试技巧

1. **启用详细日志**
   ```cpp
   esp_log_level_set("WifiManager", ESP_LOG_DEBUG);
   ```

2. **检查统计信息**
   ```cpp
   auto stats = wifi.GetStats();
   // 分析连接成功率和失败原因
   ```

3. **使用JSON接口**
   ```cpp
   std::string status = wifi.GetStatusJSON();
   // 分析详细状态信息
   ```

## 版本历史

- v1.0.0 - 初始版本，包含基本WiFi管理功能
- v1.1.0 - 添加配网模式和SmartConfig支持
- v1.2.0 - 添加JSON接口和统计信息
- v1.3.0 - 优化性能和内存使用
- v1.4.0 - 添加多语言支持和现代化UI

## 许可证

本组件遵循项目的开源许可证。

## 贡献

欢迎提交问题报告和功能请求。在提交代码前，请确保：
1. 代码风格符合项目规范
2. 添加适当的测试用例
3. 更新相关文档