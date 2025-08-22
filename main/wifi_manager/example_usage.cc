// WiFi管理器使用示例
// 此文件展示了如何在项目中使用WiFi管理器

#include "wifi_manager.h"
#include "esp_log.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

using namespace xiaozhi;

static const char* TAG = "WiFiExample";

// WiFi事件回调函数
void wifi_event_callback(WifiState state, const std::string& info) {
    switch (state) {
        case WifiState::IDLE:
            ESP_LOGI(TAG, "WiFi状态: 空闲");
            break;
        case WifiState::SCANNING:
            ESP_LOGI(TAG, "WiFi状态: 扫描中");
            break;
        case WifiState::CONNECTING:
            ESP_LOGI(TAG, "WiFi状态: 连接中 - %s", info.c_str());
            break;
        case WifiState::CONNECTED:
            ESP_LOGI(TAG, "WiFi状态: 已连接 - %s", info.c_str());
            break;
        case WifiState::DISCONNECTED:
            ESP_LOGI(TAG, "WiFi状态: 已断开 - %s", info.c_str());
            break;
        case WifiState::CONFIG_MODE:
            ESP_LOGI(TAG, "WiFi状态: 配网模式");
            break;
        case WifiState::SMARTCONFIG:
            ESP_LOGI(TAG, "WiFi状态: SmartConfig模式");
            break;
        case WifiState::ERROR:
            ESP_LOGE(TAG, "WiFi状态: 错误 - %s", info.c_str());
            break;
    }
}

// WiFi连接回调函数
void wifi_connect_callback(bool success, const std::string& ssid, const std::string& ip) {
    if (success) {
        ESP_LOGI(TAG, "连接成功: SSID=%s, IP=%s", ssid.c_str(), ip.c_str());
    } else {
        ESP_LOGE(TAG, "连接失败: SSID=%s", ssid.c_str());
    }
}

// WiFi扫描回调函数
void wifi_scan_callback(const std::vector<WifiNetworkInfo>& networks) {
    ESP_LOGI(TAG, "扫描到 %d 个网络:", networks.size());
    for (const auto& network : networks) {
        ESP_LOGI(TAG, "  SSID: %s, RSSI: %d, 信道: %d, 已保存: %s",
                 network.ssid.c_str(), network.rssi, network.channel,
                 network.is_saved ? "是" : "否");
    }
}

// 基本使用示例
void basic_usage_example() {
    ESP_LOGI(TAG, "=== 基本使用示例 ===");
    
    // 获取WiFi管理器实例
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 配置WiFi管理器
    WifiConfig config;
    config.device_name_prefix = "XiaoZhi";
    config.language = "zh-CN";
    config.max_retry_count = 3;
    config.scan_interval_ms = 30000;  // 30秒扫描一次
    config.connect_timeout_ms = 10000;  // 10秒连接超时
    config.auto_reconnect = true;
    config.remember_bssid = true;
    config.max_tx_power = 78;  // 最大发射功率
    config.enable_power_save = false;
    
    // 设置回调函数
    wifi.SetEventCallback(wifi_event_callback);
    wifi.SetConnectCallback(wifi_connect_callback);
    wifi.SetScanCallback(wifi_scan_callback);
    
    // 初始化WiFi管理器
    if (!wifi.Initialize(config)) {
        ESP_LOGE(TAG, "WiFi管理器初始化失败");
        return;
    }
    
    // 启动WiFi管理器
    if (!wifi.Start()) {
        ESP_LOGE(TAG, "WiFi管理器启动失败");
        return;
    }
    
    ESP_LOGI(TAG, "WiFi管理器启动成功");
    
    // 等待一段时间，让自动连接尝试完成
    vTaskDelay(pdMS_TO_TICKS(5000));
    
    // 检查连接状态
    if (wifi.IsConnected()) {
        ESP_LOGI(TAG, "已连接到: %s", wifi.GetConnectedSSID().c_str());
        ESP_LOGI(TAG, "IP地址: %s", wifi.GetIPAddress().c_str());
        ESP_LOGI(TAG, "信号强度: %d dBm", wifi.GetRSSI());
        ESP_LOGI(TAG, "信道: %d", wifi.GetChannel());
    } else {
        ESP_LOGI(TAG, "未连接到任何网络");
    }
}

// 手动连接示例
void manual_connect_example() {
    ESP_LOGI(TAG, "=== 手动连接示例 ===");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 手动连接到指定网络
    std::string ssid = "YourWiFiSSID";
    std::string password = "YourWiFiPassword";
    
    ESP_LOGI(TAG, "尝试连接到: %s", ssid.c_str());
    
    if (wifi.ConnectToNetwork(ssid, password)) {
        ESP_LOGI(TAG, "连接请求已发送");
        
        // 等待连接完成
        if (wifi.WaitForConnection(15000)) {  // 等待15秒
            ESP_LOGI(TAG, "连接成功!");
            ESP_LOGI(TAG, "IP地址: %s", wifi.GetIPAddress().c_str());
        } else {
            ESP_LOGE(TAG, "连接超时");
        }
    } else {
        ESP_LOGE(TAG, "连接请求失败");
    }
}

// 配网模式示例
void config_mode_example() {
    ESP_LOGI(TAG, "=== 配网模式示例 ===");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 启动配网模式
    if (wifi.StartConfigMode()) {
        ESP_LOGI(TAG, "配网模式已启动");
        ESP_LOGI(TAG, "配网SSID: %s", wifi.GetConfigModeSSID().c_str());
        ESP_LOGI(TAG, "配网URL: %s", wifi.GetConfigModeURL().c_str());
        
        // 保持配网模式60秒
        vTaskDelay(pdMS_TO_TICKS(60000));
        
        // 停止配网模式
        wifi.StopConfigMode();
        ESP_LOGI(TAG, "配网模式已停止");
    } else {
        ESP_LOGE(TAG, "启动配网模式失败");
    }
}

// SmartConfig示例
void smartconfig_example() {
    ESP_LOGI(TAG, "=== SmartConfig示例 ===");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 启动SmartConfig
    if (wifi.StartSmartConfig()) {
        ESP_LOGI(TAG, "SmartConfig已启动，请使用手机APP进行配网");
        
        // 等待SmartConfig完成（最多2分钟）
        int timeout = 120;  // 120秒
        while (timeout > 0 && wifi.IsSmartConfigRunning()) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            timeout--;
            
            if (wifi.IsConnected()) {
                ESP_LOGI(TAG, "SmartConfig配网成功!");
                break;
            }
        }
        
        if (timeout <= 0) {
            ESP_LOGW(TAG, "SmartConfig超时");
        }
        
        // 停止SmartConfig
        wifi.StopSmartConfig();
        ESP_LOGI(TAG, "SmartConfig已停止");
    } else {
        ESP_LOGE(TAG, "启动SmartConfig失败");
    }
}

// 网络管理示例
void network_management_example() {
    ESP_LOGI(TAG, "=== 网络管理示例 ===");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 获取已保存的网络
    auto saved_networks = wifi.GetSavedNetworks();
    ESP_LOGI(TAG, "已保存的网络数量: %d", saved_networks.size());
    
    for (size_t i = 0; i < saved_networks.size(); i++) {
        const auto& network = saved_networks[i];
        ESP_LOGI(TAG, "  [%d] SSID: %s, RSSI: %d", 
                 i, network.ssid.c_str(), network.rssi);
    }
    
    // 启动网络扫描
    if (wifi.StartScan()) {
        ESP_LOGI(TAG, "网络扫描已启动");
        
        // 等待扫描完成
        vTaskDelay(pdMS_TO_TICKS(5000));
        
        // 获取扫描结果
        auto scanned_networks = wifi.GetScannedNetworks();
        ESP_LOGI(TAG, "扫描到的网络数量: %d", scanned_networks.size());
        
        for (const auto& network : scanned_networks) {
            ESP_LOGI(TAG, "  SSID: %s, RSSI: %d, 信道: %d, 已保存: %s",
                     network.ssid.c_str(), network.rssi, network.channel,
                     network.is_saved ? "是" : "否");
        }
    }
}

// 统计信息示例
void stats_example() {
    ESP_LOGI(TAG, "=== 统计信息示例 ===");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 获取统计信息
    auto stats = wifi.GetStats();
    
    ESP_LOGI(TAG, "WiFi统计信息:");
    ESP_LOGI(TAG, "  总连接次数: %u", stats.total_connections);
    ESP_LOGI(TAG, "  成功连接次数: %u", stats.successful_connections);
    ESP_LOGI(TAG, "  失败连接次数: %u", stats.failed_connections);
    ESP_LOGI(TAG, "  断开连接次数: %u", stats.disconnections);
    ESP_LOGI(TAG, "  扫描次数: %u", stats.scan_count);
    ESP_LOGI(TAG, "  配网模式次数: %u", stats.config_mode_count);
    ESP_LOGI(TAG, "  SmartConfig次数: %u", stats.smartconfig_count);
    ESP_LOGI(TAG, "  总连接时间: %llu 秒", stats.total_connected_time);
    ESP_LOGI(TAG, "  最后连接时间: %llu", stats.last_connected_time);
}

// JSON接口示例
void json_interface_example() {
    ESP_LOGI(TAG, "=== JSON接口示例 ===");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 获取状态JSON
    std::string status_json = wifi.GetStatusJSON();
    ESP_LOGI(TAG, "状态JSON: %s", status_json.c_str());
    
    // 获取网络JSON
    std::string networks_json = wifi.GetNetworksJSON();
    ESP_LOGI(TAG, "网络JSON: %s", networks_json.c_str());
    
    // 获取配置JSON
    std::string config_json = wifi.GetConfigJSON();
    ESP_LOGI(TAG, "配置JSON: %s", config_json.c_str());
}

// 主示例函数
extern "C" void wifi_manager_example_task(void* pvParameters) {
    ESP_LOGI(TAG, "WiFi管理器示例开始");
    
    // 基本使用示例
    basic_usage_example();
    
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // 网络管理示例
    network_management_example();
    
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // 统计信息示例
    stats_example();
    
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // JSON接口示例
    json_interface_example();
    
    // 如果需要测试其他功能，可以取消注释以下代码
    /*
    vTaskDelay(pdMS_TO_TICKS(2000));
    manual_connect_example();
    
    vTaskDelay(pdMS_TO_TICKS(2000));
    config_mode_example();
    
    vTaskDelay(pdMS_TO_TICKS(2000));
    smartconfig_example();
    */
    
    ESP_LOGI(TAG, "WiFi管理器示例结束");
    vTaskDelete(nullptr);
}

// 启动示例的函数
extern "C" void start_wifi_manager_example() {
    xTaskCreate(wifi_manager_example_task, "wifi_example", 8192, nullptr, 5, nullptr);
}