#pragma once

#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <mutex>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_http_server.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/timers.h"
#include "nvs_flash.h"
#include "cJSON.h"

namespace xiaozhi {

/**
 * @brief WiFi管理器 - 统一的WiFi连接和配网管理组件
 * 
 * 这个组件整合了WiFi站点连接、配网AP、SmartConfig等功能，
 * 提供简单易用的API接口，支持多种配网方式和高级配置选项。
 * 
 * 主要功能：
 * - WiFi站点连接管理
 * - 配网AP模式
 * - SmartConfig智能配网
 * - 网络扫描和管理
 * - 配置持久化存储
 * - 事件回调机制
 * - 统计信息收集
 * 
 * 使用示例：
 * ```cpp
 * auto& wifi = WifiManager::GetInstance();
 * wifi.Initialize();
 * wifi.SetEventCallback([](WifiEvent event, const std::string& data) {
 *     // 处理WiFi事件
 * });
 * wifi.Start();
 * ```
 */
class WifiManager {
public:
    // WiFi连接状态枚举
    enum class WifiState {
        IDLE,           // 空闲状态
        SCANNING,       // 正在扫描
        CONNECTING,     // 正在连接
        CONNECTED,      // 已连接
        DISCONNECTED,   // 已断开
        CONFIG_MODE,    // 配网模式
        SMARTCONFIG,    // SmartConfig模式
        ERROR           // 错误状态
    };

    // WiFi事件类型
    enum class WifiEvent {
        SCAN_STARTED,       // 扫描开始
        SCAN_COMPLETED,     // 扫描完成
        CONNECTING,         // 开始连接
        CONNECTED,          // 连接成功
        DISCONNECTED,       // 连接断开
        CONFIG_MODE_STARTED,// 配网模式启动
        CONFIG_MODE_STOPPED,// 配网模式停止
        SMARTCONFIG_STARTED,// SmartConfig启动
        SMARTCONFIG_STOPPED,// SmartConfig停止
        NETWORK_SAVED,      // 网络已保存
        ERROR_OCCURRED      // 发生错误
    };

    // 网络信息结构
    struct NetworkInfo {
        std::string ssid;           // 网络名称
        std::string bssid;          // MAC地址
        int8_t rssi;               // 信号强度
        uint8_t channel;           // 信道
        wifi_auth_mode_t auth_mode; // 认证模式
        bool is_saved;             // 是否已保存
        
        NetworkInfo() : rssi(0), channel(0), auth_mode(WIFI_AUTH_OPEN), is_saved(false) {}
    };

    // 已保存的网络信息
    struct SavedNetwork {
        std::string ssid;
        std::string password;
        std::string bssid;          // 可选，用于指定特定AP
        bool remember_bssid;        // 是否记住BSSID
        int priority;               // 优先级（数值越小优先级越高）
        
        SavedNetwork() : remember_bssid(false), priority(0) {}
    };

    // WiFi配置选项
    struct WifiConfig {
        std::string device_name;        // 设备名称
        std::string ap_ssid_prefix;     // 配网AP的SSID前缀
        std::string ap_password;        // 配网AP密码（可选）
        uint8_t max_retry_count;        // 最大重试次数
        uint32_t retry_interval_ms;     // 重试间隔（毫秒）
        uint32_t scan_interval_ms;      // 扫描间隔（毫秒）
        bool auto_reconnect;            // 是否自动重连
        bool save_networks;             // 是否保存网络配置
        uint8_t max_tx_power;          // 最大发射功率
        wifi_ps_type_t power_save_mode; // 省电模式
        std::string ota_url;           // OTA升级URL
        
        WifiConfig() : 
            device_name("XiaoZhi"),
            ap_ssid_prefix("XiaoZhi-"),
            max_retry_count(5),
            retry_interval_ms(5000),
            scan_interval_ms(10000),
            auto_reconnect(true),
            save_networks(true),
            max_tx_power(20),
            power_save_mode(WIFI_PS_MIN_MODEM),
            ota_url("") {}
    };

    // 统计信息
    struct Statistics {
        uint32_t total_connections;     // 总连接次数
        uint32_t successful_connections;// 成功连接次数
        uint32_t failed_connections;    // 失败连接次数
        uint32_t disconnections;        // 断开连接次数
        uint32_t scan_count;           // 扫描次数
        uint32_t config_mode_count;    // 配网模式启动次数
        uint32_t smartconfig_count;    // SmartConfig启动次数
        uint64_t total_connected_time; // 总连接时间（毫秒）
        uint64_t last_connected_time;  // 上次连接时间戳
        
        Statistics() : 
            total_connections(0),
            successful_connections(0),
            failed_connections(0),
            disconnections(0),
            scan_count(0),
            config_mode_count(0),
            smartconfig_count(0),
            total_connected_time(0),
            last_connected_time(0) {}
    };

    // 事件回调函数类型
    using EventCallback = std::function<void(WifiEvent event, const std::string& data)>;

    // 获取单例实例
    static WifiManager& GetInstance();

    // 禁用拷贝构造和赋值
    WifiManager(const WifiManager&) = delete;
    WifiManager& operator=(const WifiManager&) = delete;

    // 初始化和清理
    esp_err_t Initialize();
    esp_err_t Deinitialize();

    // 启动和停止
    esp_err_t Start();
    esp_err_t Stop();

    // 连接管理
    esp_err_t ConnectToNetwork(const std::string& ssid, const std::string& password, 
                              const std::string& bssid = "");
    esp_err_t Disconnect();
    bool IsConnected() const;
    esp_err_t WaitForConnection(uint32_t timeout_ms = 30000);

    // 配网模式
    esp_err_t StartConfigMode();
    esp_err_t StopConfigMode();
    bool IsInConfigMode() const;
    std::string GetConfigModeSSID() const;
    std::string GetConfigModeURL() const;

    // 网络扫描
    esp_err_t StartScan();
    esp_err_t StopScan();
    std::vector<NetworkInfo> GetScannedNetworks() const;

    // 网络管理
    esp_err_t SaveNetwork(const std::string& ssid, const std::string& password,
                         const std::string& bssid = "", bool remember_bssid = false);
    esp_err_t RemoveNetwork(const std::string& ssid);
    esp_err_t ClearSavedNetworks();
    esp_err_t SetDefaultNetwork(const std::string& ssid);
    std::vector<SavedNetwork> GetSavedNetworks() const;

    // 状态查询
    WifiState GetCurrentState() const;
    std::string GetConnectedSSID() const;
    std::string GetIPAddress() const;
    int8_t GetRSSI() const;
    uint8_t GetChannel() const;
    std::string GetMACAddress() const;

    // 配置管理
    esp_err_t SetConfig(const WifiConfig& config);
    WifiConfig GetConfig() const;
    esp_err_t SetPowerSaveMode(wifi_ps_type_t mode);
    esp_err_t SetMaxTxPower(uint8_t power);

    // 事件回调
    void SetEventCallback(EventCallback callback);

    // SmartConfig
    esp_err_t StartSmartConfig();
    esp_err_t StopSmartConfig();
    bool IsSmartConfigRunning() const;

    // 统计信息
    Statistics GetStatistics() const;
    void ResetStatistics();

    // JSON接口（用于Web API）
    std::string GetStatusJSON() const;
    std::string GetNetworksJSON() const;
    std::string GetConfigJSON() const;
    esp_err_t SetConfigFromJSON(const std::string& json);

private:
    // 私有构造函数（单例模式）
    WifiManager();
    ~WifiManager();

    // 内部状态
    mutable std::mutex mutex_;
    bool initialized_;
    bool started_;
    WifiState current_state_;
    WifiConfig config_;
    Statistics stats_;
    EventCallback event_callback_;

    // ESP-IDF相关句柄
    esp_netif_t* sta_netif_;
    esp_netif_t* ap_netif_;
    esp_event_handler_instance_t wifi_event_handler_;
    esp_event_handler_instance_t ip_event_handler_;
    esp_event_handler_instance_t smartconfig_event_handler_;
    EventGroupHandle_t wifi_event_group_;
    TimerHandle_t scan_timer_;
    TimerHandle_t reconnect_timer_;

    // 网络信息
    std::vector<NetworkInfo> scanned_networks_;
    std::vector<SavedNetwork> saved_networks_;
    std::string connected_ssid_;
    std::string connected_ip_;
    int8_t connected_rssi_;
    uint8_t connected_channel_;

    // 配网模式
    bool config_mode_active_;
    httpd_handle_t config_server_;
    std::string config_mode_ssid_;

    // SmartConfig
    bool smartconfig_active_;

    // 内部方法
    void UpdateState(WifiState new_state);
    void LoadSavedNetworks();
    void SaveNetworksToNVS();
    void LoadConfigFromNVS();
    void SaveConfigToNVS();

    // 事件处理器
    static void WifiEventHandler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data);
    static void IPEventHandler(void* arg, esp_event_base_t event_base,
                             int32_t event_id, void* event_data);
    static void SmartConfigEventHandler(void* arg, esp_event_base_t event_base,
                                      int32_t event_id, void* event_data);

    // 定时器回调
    static void ScanTimerCallback(TimerHandle_t timer);
    static void ReconnectTimerCallback(TimerHandle_t timer);

    // 网络操作
    esp_err_t StartWifiStation();
    esp_err_t StopWifiStation();
    esp_err_t StartWifiAP();
    esp_err_t StopWifiAP();

    // 配网服务器
    esp_err_t StartConfigServer();
    esp_err_t StopConfigServer();
    esp_err_t StartDNSServer();
    esp_err_t StopDNSServer();

    // 辅助方法
    std::string GenerateDeviceSSID() const;
    bool IsValidSSID(const std::string& ssid) const;
    bool IsValidPassword(const std::string& password) const;
    SavedNetwork* FindSavedNetwork(const std::string& ssid);
    void SortNetworksByRSSI();

    // 常量定义
    static constexpr const char* NVS_NAMESPACE = "wifi_manager";
    static constexpr int WIFI_CONNECTED_BIT = BIT0;
    static constexpr int WIFI_FAIL_BIT = BIT1;
    static constexpr int SMARTCONFIG_DONE_BIT = BIT2;

    // 外部HTML资源引用
    extern const char wifi_config_html_start[] asm("_binary_wifi_config_html_start");
    extern const char wifi_config_html_end[] asm("_binary_wifi_config_html_end");
    extern const char success_html_start[] asm("_binary_success_html_start");
    extern const char success_html_end[] asm("_binary_success_html_end");
};

} // namespace xiaozhi