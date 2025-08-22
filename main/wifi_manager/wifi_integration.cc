#include "wifi_manager.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

static const char* TAG = "WiFiIntegration";

using namespace xiaozhi;

// WiFi事件回调函数
void wifi_event_handler(WifiState state, const std::string& info) {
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
            ESP_LOGI(TAG, "WiFi状态: 配网模式 - %s", info.c_str());
            break;
        case WifiState::SMARTCONFIG:
            ESP_LOGI(TAG, "WiFi状态: SmartConfig模式");
            break;
        case WifiState::ERROR:
            ESP_LOGE(TAG, "WiFi状态: 错误 - %s", info.c_str());
            break;
    }
}

// 扫描结果回调函数
void scan_result_handler(const std::vector<WifiNetworkInfo>& networks) {
    ESP_LOGI(TAG, "扫描完成，发现 %d 个网络:", networks.size());
    for (const auto& network : networks) {
        ESP_LOGI(TAG, "  %s (RSSI: %d, 信道: %d, %s)", 
                 network.ssid.c_str(), 
                 network.rssi, 
                 network.channel,
                 network.is_saved ? "已保存" : "新网络");
    }
}

// 连接结果回调函数
void connect_result_handler(bool success, const std::string& message) {
    if (success) {
        ESP_LOGI(TAG, "连接成功: %s", message.c_str());
    } else {
        ESP_LOGE(TAG, "连接失败: %s", message.c_str());
    }
}

// WiFi管理任务
void wifi_management_task(void* pvParameters) {
    ESP_LOGI(TAG, "启动WiFi管理任务");
    
    // 获取WiFi管理器实例
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 配置WiFi管理器
    WifiConfig config;
    config.device_name_prefix = "XiaoZhi";
    config.language = "zh-CN";
    config.auto_reconnect = true;
    config.remember_bssid = true;
    config.max_retry_count = 3;
    config.scan_interval_ms = 30000;
    config.connect_timeout_ms = 15000;
    config.enable_power_save = false;
    config.max_tx_power = 78;  // 19.5 dBm
    
    // 初始化WiFi管理器
    if (!wifi.Initialize(config)) {
        ESP_LOGE(TAG, "WiFi管理器初始化失败");
        vTaskDelete(NULL);
        return;
    }
    
    // 设置回调函数
    wifi.SetEventCallback(wifi_event_handler);
    wifi.SetScanCallback(scan_result_handler);
    wifi.SetConnectCallback(connect_result_handler);
    
    // 启动WiFi管理器
    if (!wifi.Start()) {
        ESP_LOGE(TAG, "WiFi管理器启动失败");
        wifi.Deinitialize();
        vTaskDelete(NULL);
        return;
    }
    
    ESP_LOGI(TAG, "WiFi管理器启动成功");
    
    // 等待一段时间让系统稳定
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // 尝试连接到已保存的网络
    if (!wifi.ConnectToSavedNetwork()) {
        ESP_LOGW(TAG, "没有已保存的网络或连接失败");
        
        // 等待一段时间后启动配网模式
        vTaskDelay(pdMS_TO_TICKS(5000));
        
        ESP_LOGI(TAG, "启动配网模式");
        if (wifi.StartConfigMode()) {
            ESP_LOGI(TAG, "配网模式已启动");
            ESP_LOGI(TAG, "配网SSID: %s", wifi.GetConfigModeSSID().c_str());
            ESP_LOGI(TAG, "配网URL: %s", wifi.GetConfigModeURL().c_str());
            
            // 等待用户配网（5分钟超时）
            int timeout = 300;  // 5分钟
            while (timeout > 0 && wifi.GetState() == WifiState::CONFIG_MODE) {
                vTaskDelay(pdMS_TO_TICKS(1000));
                timeout--;
                
                // 每30秒输出一次状态
                if (timeout % 30 == 0) {
                    ESP_LOGI(TAG, "配网模式运行中，剩余时间: %d 秒", timeout);
                }
            }
            
            if (timeout == 0) {
                ESP_LOGW(TAG, "配网模式超时，停止配网");
                wifi.StopConfigMode();
            }
        } else {
            ESP_LOGE(TAG, "启动配网模式失败");
        }
    }
    
    // 主循环
    while (true) {
        // 检查WiFi状态
        WifiState state = wifi.GetState();
        
        if (state == WifiState::CONNECTED) {
            // 已连接，输出连接信息
            ESP_LOGI(TAG, "当前连接信息:");
            ESP_LOGI(TAG, "  SSID: %s", wifi.GetConnectedSSID().c_str());
            ESP_LOGI(TAG, "  IP地址: %s", wifi.GetIPAddress().c_str());
            ESP_LOGI(TAG, "  RSSI: %d dBm", wifi.GetRSSI());
            ESP_LOGI(TAG, "  信道: %d", wifi.GetChannel());
            ESP_LOGI(TAG, "  MAC地址: %s", wifi.GetMACAddress().c_str());
            
            // 输出统计信息
            WifiStats stats = wifi.GetStats();
            ESP_LOGI(TAG, "统计信息:");
            ESP_LOGI(TAG, "  总连接次数: %lu", stats.total_connections);
            ESP_LOGI(TAG, "  成功连接次数: %lu", stats.successful_connections);
            ESP_LOGI(TAG, "  失败连接次数: %lu", stats.failed_connections);
            ESP_LOGI(TAG, "  断开次数: %lu", stats.disconnections);
            ESP_LOGI(TAG, "  扫描次数: %lu", stats.scan_count);
            
            // 每60秒输出一次状态
            vTaskDelay(pdMS_TO_TICKS(60000));
        } else if (state == WifiState::DISCONNECTED || state == WifiState::ERROR) {
            // 连接断开或出错，尝试重连
            ESP_LOGW(TAG, "WiFi连接断开，尝试重连");
            if (!wifi.ConnectToSavedNetwork()) {
                ESP_LOGW(TAG, "重连失败，等待自动重连");
            }
            vTaskDelay(pdMS_TO_TICKS(10000));
        } else {
            // 其他状态，等待
            vTaskDelay(pdMS_TO_TICKS(5000));
        }
    }
    
    // 清理（通常不会执行到这里）
    wifi.Stop();
    wifi.Deinitialize();
    vTaskDelete(NULL);
}

// 初始化函数
extern "C" void wifi_integration_init() {
    ESP_LOGI(TAG, "初始化WiFi集成模块");
    
    // 创建WiFi管理任务
    xTaskCreate(wifi_management_task, "wifi_mgmt", 8192, NULL, 5, NULL);
}

// 获取WiFi管理器实例的C接口
extern "C" void* get_wifi_manager() {
    return &WifiManager::GetInstance();
}

// 检查WiFi连接状态的C接口
extern "C" bool is_wifi_connected() {
    WifiManager& wifi = WifiManager::GetInstance();
    return wifi.IsConnected();
}

// 获取WiFi状态的C接口
extern "C" int get_wifi_state() {
    WifiManager& wifi = WifiManager::GetInstance();
    return static_cast<int>(wifi.GetState());
}

// 获取连接的SSID的C接口
extern "C" const char* get_connected_ssid() {
    static std::string ssid;
    WifiManager& wifi = WifiManager::GetInstance();
    ssid = wifi.GetConnectedSSID();
    return ssid.c_str();
}

// 获取IP地址的C接口
extern "C" const char* get_ip_address() {
    static std::string ip;
    WifiManager& wifi = WifiManager::GetInstance();
    ip = wifi.GetIPAddress();
    return ip.c_str();
}

// 启动配网模式的C接口
extern "C" bool start_config_mode() {
    WifiManager& wifi = WifiManager::GetInstance();
    return wifi.StartConfigMode();
}

// 停止配网模式的C接口
extern "C" bool stop_config_mode() {
    WifiManager& wifi = WifiManager::GetInstance();
    return wifi.StopConfigMode();
}

// 启动SmartConfig的C接口
extern "C" bool start_smart_config() {
    WifiManager& wifi = WifiManager::GetInstance();
    return wifi.StartSmartConfig();
}

// 停止SmartConfig的C接口
extern "C" bool stop_smart_config() {
    WifiManager& wifi = WifiManager::GetInstance();
    return wifi.StopSmartConfig();
}

// 连接到指定网络的C接口
extern "C" bool connect_to_network(const char* ssid, const char* password) {
    if (!ssid) return false;
    
    WifiManager& wifi = WifiManager::GetInstance();
    return wifi.ConnectToNetwork(ssid, password ? password : "");
}

// 断开WiFi连接的C接口
extern "C" bool disconnect_wifi() {
    WifiManager& wifi = WifiManager::GetInstance();
    return wifi.Disconnect();
}

// 获取扫描结果数量的C接口
extern "C" int get_scanned_networks_count() {
    WifiManager& wifi = WifiManager::GetInstance();
    auto networks = wifi.GetScannedNetworks();
    return networks.size();
}

// 获取扫描结果的C接口
extern "C" bool get_scanned_network(int index, char* ssid, int ssid_len, int* rssi, int* channel, int* auth_mode) {
    if (!ssid || ssid_len <= 0) return false;
    
    WifiManager& wifi = WifiManager::GetInstance();
    auto networks = wifi.GetScannedNetworks();
    
    if (index < 0 || index >= static_cast<int>(networks.size())) {
        return false;
    }
    
    const auto& network = networks[index];
    strncpy(ssid, network.ssid.c_str(), ssid_len - 1);
    ssid[ssid_len - 1] = '\0';
    
    if (rssi) *rssi = network.rssi;
    if (channel) *channel = network.channel;
    if (auth_mode) *auth_mode = static_cast<int>(network.auth_mode);
    
    return true;
}