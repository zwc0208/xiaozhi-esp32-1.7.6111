# WiFi管理器快速使用指南

## 简介

WiFi管理器是为小智ESP32项目设计的统一WiFi连接和配网管理组件，提供了完整的WiFi管理功能，包括自动连接、配网模式、SmartConfig等。

## 快速开始

### 1. 在main.c中集成

```c
#include "wifi_integration.h"

void app_main() {
    // 初始化NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // 初始化WiFi管理器
    wifi_integration_init();
    
    // 你的其他初始化代码...
}
```

### 2. 检查WiFi状态

```c
// 检查是否已连接
if (is_wifi_connected()) {
    printf("WiFi已连接到: %s\n", get_connected_ssid());
    printf("IP地址: %s\n", get_ip_address());
} else {
    printf("WiFi未连接，当前状态: %d\n", get_wifi_state());
}
```

### 3. 手动连接网络

```c
// 连接到指定网络
if (connect_to_network("YourWiFiName", "YourPassword")) {
    printf("连接请求已发送\n");
} else {
    printf("连接请求失败\n");
}
```

### 4. 启动配网模式

```c
// 启动配网模式
if (start_config_mode()) {
    printf("配网模式已启动\n");
    printf("请连接到设备WiFi热点并访问 http://192.168.4.1 进行配网\n");
    
    // 等待配网完成或超时
    // ...
    
    // 停止配网模式
    stop_config_mode();
}
```

### 5. 使用SmartConfig

```c
// 启动SmartConfig
if (start_smart_config()) {
    printf("SmartConfig已启动，请使用手机APP进行配网\n");
    
    // 等待配网完成
    while (!is_wifi_connected()) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    
    // 停止SmartConfig
    stop_smart_config();
}
```

## WiFi状态说明

| 状态值 | 状态名称 | 说明 |
|--------|----------|------|
| 0 | IDLE | 空闲状态，WiFi已初始化但未连接 |
| 1 | SCANNING | 正在扫描可用网络 |
| 2 | CONNECTING | 正在连接到网络 |
| 3 | CONNECTED | 已成功连接到网络 |
| 4 | DISCONNECTED | 连接已断开 |
| 5 | CONFIG_MODE | 配网模式，设备作为AP提供配网服务 |
| 6 | SMARTCONFIG | SmartConfig模式，等待手机APP配网 |
| 7 | ERROR | 错误状态 |

## 配网流程

### Web配网模式

1. 调用 `start_config_mode()` 启动配网模式
2. 设备会创建一个名为 "XiaoZhi-XXXX" 的WiFi热点
3. 用户连接到这个热点
4. 浏览器访问 http://192.168.4.1
5. 在网页上选择WiFi网络并输入密码
6. 设备自动连接到指定网络并重启

### SmartConfig配网

1. 调用 `start_smart_config()` 启动SmartConfig
2. 用户使用支持ESP-Touch的手机APP
3. 在APP中输入WiFi信息
4. 设备自动接收配网信息并连接

## 高级功能

### C++接口

如果你的项目使用C++，可以直接使用WiFi管理器类：

```cpp
#include "wifi_manager.h"

using namespace xiaozhi;

WifiManager& wifi = WifiManager::GetInstance();

// 设置回调函数
wifi.SetEventCallback([](WifiState state, const std::string& info) {
    // 处理WiFi状态变化
});

// 获取详细信息
auto networks = wifi.GetScannedNetworks();
auto stats = wifi.GetStats();
std::string status_json = wifi.GetStatusJSON();
```

### 配置选项

可以通过menuconfig配置WiFi管理器的各种参数：

```bash
idf.py menuconfig
# 进入 "WiFi Manager Configuration" 菜单
```

主要配置项：
- 最大保存网络数量
- 扫描和连接超时时间
- 设备名称前缀
- 默认语言
- 功率管理设置

## 故障排除

### 常见问题

1. **初始化失败**
   - 检查NVS是否正确初始化
   - 确保有足够的内存空间

2. **连接失败**
   - 检查SSID和密码是否正确
   - 确认网络信号强度足够
   - 检查网络加密方式是否支持

3. **配网模式无法访问**
   - 确认设备AP模式已启动
   - 检查手机是否正确连接到设备热点
   - 尝试访问 http://192.168.4.1

4. **SmartConfig失败**
   - 确保手机和设备在同一频段（2.4GHz）
   - 检查SmartConfig APP版本
   - 确认网络环境稳定

### 调试信息

启用详细日志：

```c
esp_log_level_set("WifiManager", ESP_LOG_DEBUG);
esp_log_level_set("WiFiIntegration", ESP_LOG_DEBUG);
```

## 示例项目

完整的示例代码请参考：
- `example_usage.cc` - 详细的C++使用示例
- `wifi_integration.cc` - C接口集成示例
- `wifi_manager_test.cc` - 功能测试示例

## 技术支持

如果遇到问题，请：
1. 检查ESP-IDF版本兼容性
2. 查看详细的错误日志
3. 参考README.md中的完整文档
4. 提交Issue到项目仓库