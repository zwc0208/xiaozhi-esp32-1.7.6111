#include "wifi_manager.h"
#include <cstring>
#include <algorithm>
#include <sstream>
#include <iomanip>

#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <freertos/task.h>
#include <esp_log.h>
#include <esp_wifi.h>
#include <esp_netif.h>
#include <esp_mac.h>
#include <esp_smartconfig.h>
#include <esp_http_server.h>
#include <nvs_flash.h>
#include <nvs.h>
#include <cJSON.h>
#include <lwip/ip_addr.h>

static const char* TAG = "WifiManager";

// NVS命名空间
static const char* NVS_NAMESPACE = "wifi_mgr";
static const char* NVS_CONFIG_KEY = "config";
static const char* NVS_NETWORKS_KEY = "networks";

// 事件位定义
#define WIFI_CONNECTED_BIT    BIT0
#define WIFI_FAIL_BIT         BIT1
#define WIFI_SCAN_DONE_BIT    BIT2

// 配网页面HTML模板
extern const char config_html_start[] asm("_binary_wifi_config_html_start");
extern const char config_html_end[] asm("_binary_wifi_config_html_end");

WifiManager& WifiManager::GetInstance() {
    static WifiManager instance;
    return instance;
}

WifiManager::WifiManager() 
    : initialized_(false)
    , started_(false)
    , current_state_(WifiState::IDLE)
    , sta_netif_(nullptr)
    , ap_netif_(nullptr)
    , wifi_event_handler_(nullptr)
    , ip_event_handler_(nullptr)
    , scan_timer_(nullptr)
    , reconnect_timer_(nullptr)
    , connected_rssi_(0)
    , connected_channel_(0)
    , config_mode_active_(false)
    , config_server_handle_(nullptr)
    , dns_server_handle_(nullptr)
    , smartconfig_active_(false)
    , sc_event_handler_(nullptr) {
    
    // 初始化统计信息
    memset(&stats_, 0, sizeof(stats_));
}

WifiManager::~WifiManager() {
    Deinitialize();
}

bool WifiManager::Initialize(const WifiConfig& config) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (initialized_) {
        ESP_LOGW(TAG, "WiFi Manager already initialized");
        return true;
    }
    
    ESP_LOGI(TAG, "Initializing WiFi Manager");
    
    // 保存配置
    config_ = config;
    
    // 初始化TCP/IP栈
    ESP_ERROR_CHECK(esp_netif_init());
    
    // 创建默认事件循环
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    // 注册WiFi事件处理器
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &WifiEventHandler, this, &wifi_event_handler_));
    
    // 注册IP事件处理器
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &IPEventHandler, this, &ip_event_handler_));
    
    // 创建网络接口
    sta_netif_ = esp_netif_create_default_wifi_sta();
    
    // 初始化WiFi
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    cfg.nvs_enable = false;  // 我们自己管理NVS
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
    // 创建扫描定时器
    esp_timer_create_args_t scan_timer_args = {
        .callback = &ScanTimerCallback,
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "wifi_scan_timer",
        .skip_unhandled_events = true
    };
    ESP_ERROR_CHECK(esp_timer_create(&scan_timer_args, &scan_timer_));
    
    // 创建重连定时器
    esp_timer_create_args_t reconnect_timer_args = {
        .callback = &ReconnectTimerCallback,
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "wifi_reconnect_timer",
        .skip_unhandled_events = true
    };
    ESP_ERROR_CHECK(esp_timer_create(&reconnect_timer_args, &reconnect_timer_));
    
    // 从NVS加载配置和网络列表
    LoadConfigFromNVS();
    LoadSavedNetworks();
    
    initialized_ = true;
    
    ESP_LOGI(TAG, "WiFi Manager initialized successfully");
    return true;
}

void WifiManager::Deinitialize() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!initialized_) {
        return;
    }
    
    ESP_LOGI(TAG, "Deinitializing WiFi Manager");
    
    // 停止所有服务
    Stop();
    StopConfigMode();
    StopSmartConfig();
    
    // 删除定时器
    if (scan_timer_) {
        esp_timer_stop(scan_timer_);
        esp_timer_delete(scan_timer_);
        scan_timer_ = nullptr;
    }
    
    if (reconnect_timer_) {
        esp_timer_stop(reconnect_timer_);
        esp_timer_delete(reconnect_timer_);
        reconnect_timer_ = nullptr;
    }
    
    // 注销事件处理器
    if (wifi_event_handler_) {
        esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler_);
        wifi_event_handler_ = nullptr;
    }
    
    if (ip_event_handler_) {
        esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, ip_event_handler_);
        ip_event_handler_ = nullptr;
    }
    
    // 清理WiFi
    esp_wifi_deinit();
    
    // 清理网络接口
    if (sta_netif_) {
        esp_netif_destroy(sta_netif_);
        sta_netif_ = nullptr;
    }
    
    if (ap_netif_) {
        esp_netif_destroy(ap_netif_);
        ap_netif_ = nullptr;
    }
    
    initialized_ = false;
    
    ESP_LOGI(TAG, "WiFi Manager deinitialized");
}

bool WifiManager::Start() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!initialized_) {
        ESP_LOGE(TAG, "WiFi Manager not initialized");
        return false;
    }
    
    if (started_) {
        ESP_LOGW(TAG, "WiFi Manager already started");
        return true;
    }
    
    ESP_LOGI(TAG, "Starting WiFi Manager");
    
    // 启动WiFi
    ESP_ERROR_CHECK(esp_wifi_start());
    
    // 设置发射功率
    if (config_.max_tx_power > 0) {
        esp_wifi_set_max_tx_power(config_.max_tx_power);
    }
    
    // 设置省电模式
    if (config_.enable_power_save) {
        esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
    } else {
        esp_wifi_set_ps(WIFI_PS_NONE);
    }
    
    started_ = true;
    UpdateState(WifiState::IDLE);
    
    // 尝试连接到已保存的网络
    if (!saved_networks_.empty() && config_.auto_reconnect) {
        ConnectToSavedNetwork();
    }
    
    ESP_LOGI(TAG, "WiFi Manager started successfully");
    return true;
}

void WifiManager::Stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!started_) {
        return;
    }
    
    ESP_LOGI(TAG, "Stopping WiFi Manager");
    
    // 停止扫描
    if (scan_timer_) {
        esp_timer_stop(scan_timer_);
    }
    
    // 停止重连
    if (reconnect_timer_) {
        esp_timer_stop(reconnect_timer_);
    }
    
    // 停止WiFi
    esp_wifi_stop();
    
    started_ = false;
    UpdateState(WifiState::IDLE);
    
    ESP_LOGI(TAG, "WiFi Manager stopped");
}

bool WifiManager::ConnectToNetwork(const std::string& ssid, const std::string& password) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!started_) {
        ESP_LOGE(TAG, "WiFi Manager not started");
        return false;
    }
    
    if (!IsValidSSID(ssid)) {
        ESP_LOGE(TAG, "Invalid SSID: %s", ssid.c_str());
        return false;
    }
    
    if (!IsValidPassword(password)) {
        ESP_LOGE(TAG, "Invalid password");
        return false;
    }
    
    ESP_LOGI(TAG, "Connecting to network: %s", ssid.c_str());
    
    // 保存当前连接信息
    connecting_ssid_ = ssid;
    connecting_password_ = password;
    
    // 设置WiFi模式为STA
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    
    // 配置WiFi连接参数
    wifi_config_t wifi_config = {};
    strncpy((char*)wifi_config.sta.ssid, ssid.c_str(), sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char*)wifi_config.sta.password, password.c_str(), sizeof(wifi_config.sta.password) - 1);
    
    // 如果启用了BSSID记忆，尝试使用保存的BSSID
    if (config_.remember_bssid) {
        auto* saved_network = FindSavedNetwork(ssid);
        if (saved_network) {
            memcpy(wifi_config.sta.bssid, saved_network->bssid, 6);
            wifi_config.sta.bssid_set = true;
            wifi_config.sta.channel = saved_network->channel;
        }
    }
    
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    
    UpdateState(WifiState::CONNECTING, ssid);
    
    // 开始连接
    esp_err_t ret = esp_wifi_connect();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start connection: %s", esp_err_to_name(ret));
        UpdateState(WifiState::ERROR, "Connection start failed");
        return false;
    }
    
    stats_.total_connections++;
    return true;
}

bool WifiManager::ConnectToSavedNetwork() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (saved_networks_.empty()) {
        ESP_LOGW(TAG, "No saved networks available");
        return false;
    }
    
    // 按RSSI排序，优先连接信号强的网络
    auto networks = saved_networks_;
    SortNetworksByRSSI(networks);
    
    for (const auto& network : networks) {
        ESP_LOGI(TAG, "Trying to connect to saved network: %s", network.ssid.c_str());
        if (ConnectToNetwork(network.ssid, network.password)) {
            return true;
        }
    }
    
    ESP_LOGW(TAG, "Failed to connect to any saved network");
    return false;
}

void WifiManager::Disconnect() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (current_state_ == WifiState::CONNECTED || current_state_ == WifiState::CONNECTING) {
        ESP_LOGI(TAG, "Disconnecting from WiFi");
        esp_wifi_disconnect();
        stats_.disconnections++;
    }
}

bool WifiManager::IsConnected() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_state_ == WifiState::CONNECTED;
}

bool WifiManager::WaitForConnection(int timeout_ms) {
    int elapsed = 0;
    const int check_interval = 100;  // 100ms
    
    while (elapsed < timeout_ms) {
        if (IsConnected()) {
            return true;
        }
        vTaskDelay(pdMS_TO_TICKS(check_interval));
        elapsed += check_interval;
    }
    
    return false;
}

bool WifiManager::StartConfigMode() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!started_) {
        ESP_LOGE(TAG, "WiFi Manager not started");
        return false;
    }
    
    if (config_mode_active_) {
        ESP_LOGW(TAG, "Config mode already active");
        return true;
    }
    
    ESP_LOGI(TAG, "Starting config mode");
    
    // 停止当前连接
    if (current_state_ == WifiState::CONNECTED || current_state_ == WifiState::CONNECTING) {
        esp_wifi_disconnect();
    }
    
    // 启动AP模式
    if (!StartWifiAP()) {
        ESP_LOGE(TAG, "Failed to start WiFi AP");
        return false;
    }
    
    // 启动配网服务器
    if (!StartConfigServer()) {
        ESP_LOGE(TAG, "Failed to start config server");
        StopWifiAP();
        return false;
    }
    
    // 启动DNS服务器
    if (!StartDNSServer()) {
        ESP_LOGE(TAG, "Failed to start DNS server");
        StopConfigServer();
        StopWifiAP();
        return false;
    }
    
    config_mode_active_ = true;
    UpdateState(WifiState::CONFIG_MODE);
    stats_.config_mode_count++;
    
    ESP_LOGI(TAG, "Config mode started successfully");
    ESP_LOGI(TAG, "SSID: %s", GetConfigModeSSID().c_str());
    ESP_LOGI(TAG, "URL: %s", GetConfigModeURL().c_str());
    
    return true;
}

void WifiManager::StopConfigMode() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!config_mode_active_) {
        return;
    }
    
    ESP_LOGI(TAG, "Stopping config mode");
    
    StopDNSServer();
    StopConfigServer();
    StopWifiAP();
    
    config_mode_active_ = false;
    
    // 恢复STA模式
    esp_wifi_set_mode(WIFI_MODE_STA);
    UpdateState(WifiState::IDLE);
    
    ESP_LOGI(TAG, "Config mode stopped");
}

bool WifiManager::IsInConfigMode() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_mode_active_;
}

std::string WifiManager::GetConfigModeSSID() const {
    return GenerateDeviceSSID();
}

std::string WifiManager::GetConfigModeURL() const {
    return "http://192.168.4.1";
}

bool WifiManager::StartScan() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!started_) {
        ESP_LOGE(TAG, "WiFi Manager not started");
        return false;
    }
    
    ESP_LOGI(TAG, "Starting WiFi scan");
    
    UpdateState(WifiState::SCANNING);
    
    wifi_scan_config_t scan_config = {
        .ssid = nullptr,
        .bssid = nullptr,
        .channel = 0,
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        .scan_time = {
            .active = {
                .min = 100,
                .max = 300
            }
        }
    };
    
    esp_err_t ret = esp_wifi_scan_start(&scan_config, false);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start scan: %s", esp_err_to_name(ret));
        return false;
    }
    
    stats_.scan_count++;
    return true;
}

void WifiManager::StopScan() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    esp_wifi_scan_stop();
    
    if (scan_timer_) {
        esp_timer_stop(scan_timer_);
    }
}

std::vector<WifiNetworkInfo> WifiManager::GetScannedNetworks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return scanned_networks_;
}

bool WifiManager::SaveNetwork(const std::string& ssid, const std::string& password) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!IsValidSSID(ssid) || !IsValidPassword(password)) {
        ESP_LOGE(TAG, "Invalid SSID or password");
        return false;
    }
    
    // 检查是否已存在
    auto it = std::find_if(saved_networks_.begin(), saved_networks_.end(),
        [&ssid](const WifiNetworkInfo& network) {
            return network.ssid == ssid;
        });
    
    if (it != saved_networks_.end()) {
        // 更新密码
        it->password = password;
        ESP_LOGI(TAG, "Updated saved network: %s", ssid.c_str());
    } else {
        // 添加新网络
        WifiNetworkInfo network;
        network.ssid = ssid;
        network.password = password;
        network.is_saved = true;
        saved_networks_.insert(saved_networks_.begin(), network);
        ESP_LOGI(TAG, "Added new saved network: %s", ssid.c_str());
    }
    
    // 限制保存的网络数量
    const size_t MAX_SAVED_NETWORKS = 10;
    if (saved_networks_.size() > MAX_SAVED_NETWORKS) {
        saved_networks_.resize(MAX_SAVED_NETWORKS);
    }
    
    SaveNetworksToNVS();
    return true;
}

bool WifiManager::RemoveNetwork(const std::string& ssid) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = std::find_if(saved_networks_.begin(), saved_networks_.end(),
        [&ssid](const WifiNetworkInfo& network) {
            return network.ssid == ssid;
        });
    
    if (it != saved_networks_.end()) {
        saved_networks_.erase(it);
        SaveNetworksToNVS();
        ESP_LOGI(TAG, "Removed saved network: %s", ssid.c_str());
        return true;
    }
    
    ESP_LOGW(TAG, "Network not found: %s", ssid.c_str());
    return false;
}

bool WifiManager::RemoveNetwork(int index) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (index < 0 || index >= saved_networks_.size()) {
        ESP_LOGE(TAG, "Invalid network index: %d", index);
        return false;
    }
    
    std::string ssid = saved_networks_[index].ssid;
    saved_networks_.erase(saved_networks_.begin() + index);
    SaveNetworksToNVS();
    ESP_LOGI(TAG, "Removed saved network at index %d: %s", index, ssid.c_str());
    return true;
}

void WifiManager::ClearAllNetworks() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    saved_networks_.clear();
    SaveNetworksToNVS();
    ESP_LOGI(TAG, "Cleared all saved networks");
}

std::vector<WifiNetworkInfo> WifiManager::GetSavedNetworks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return saved_networks_;
}

bool WifiManager::SetDefaultNetwork(const std::string& ssid) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = std::find_if(saved_networks_.begin(), saved_networks_.end(),
        [&ssid](const WifiNetworkInfo& network) {
            return network.ssid == ssid;
        });
    
    if (it != saved_networks_.end()) {
        // 移动到列表开头
        WifiNetworkInfo network = *it;
        saved_networks_.erase(it);
        saved_networks_.insert(saved_networks_.begin(), network);
        SaveNetworksToNVS();
        ESP_LOGI(TAG, "Set default network: %s", ssid.c_str());
        return true;
    }
    
    ESP_LOGW(TAG, "Network not found: %s", ssid.c_str());
    return false;
}

bool WifiManager::SetDefaultNetwork(int index) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (index < 0 || index >= saved_networks_.size()) {
        ESP_LOGE(TAG, "Invalid network index: %d", index);
        return false;
    }
    
    if (index == 0) {
        return true;  // 已经是默认网络
    }
    
    // 移动到列表开头
    WifiNetworkInfo network = saved_networks_[index];
    saved_networks_.erase(saved_networks_.begin() + index);
    saved_networks_.insert(saved_networks_.begin(), network);
    SaveNetworksToNVS();
    ESP_LOGI(TAG, "Set default network at index %d: %s", index, network.ssid.c_str());
    return true;
}

WifiState WifiManager::GetState() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_state_;
}

std::string WifiManager::GetConnectedSSID() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_state_ == WifiState::CONNECTED ? connected_ssid_ : "";
}

std::string WifiManager::GetIPAddress() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_state_ == WifiState::CONNECTED ? connected_ip_ : "";
}

int8_t WifiManager::GetRSSI() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_state_ == WifiState::CONNECTED ? connected_rssi_ : 0;
}

uint8_t WifiManager::GetChannel() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_state_ == WifiState::CONNECTED ? connected_channel_ : 0;
}

std::string WifiManager::GetMACAddress() const {
    uint8_t mac[6];
    esp_wifi_get_mac(WIFI_IF_STA, mac);
    
    std::stringstream ss;
    for (int i = 0; i < 6; i++) {
        if (i > 0) ss << ":";
        ss << std::hex << std::setw(2) << std::setfill('0') << (int)mac[i];
    }
    
    return ss.str();
}

void WifiManager::SetConfig(const WifiConfig& config) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = config;
    SaveConfigToNVS();
}

WifiConfig WifiManager::GetConfig() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
}

void WifiManager::SetPowerSaveMode(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_.enable_power_save = enabled;
    
    if (started_) {
        esp_wifi_set_ps(enabled ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
    }
    
    SaveConfigToNVS();
}

void WifiManager::SetMaxTxPower(int8_t power) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_.max_tx_power = power;
    
    if (started_) {
        esp_wifi_set_max_tx_power(power);
    }
    
    SaveConfigToNVS();
}

void WifiManager::SetEventCallback(WifiEventCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    event_callback_ = callback;
}

void WifiManager::SetScanCallback(WifiScanCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    scan_callback_ = callback;
}

void WifiManager::SetConnectCallback(WifiConnectCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    connect_callback_ = callback;
}

bool WifiManager::StartSmartConfig() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!started_) {
        ESP_LOGE(TAG, "WiFi Manager not started");
        return false;
    }
    
    if (smartconfig_active_) {
        ESP_LOGW(TAG, "SmartConfig already active");
        return true;
    }
    
    ESP_LOGI(TAG, "Starting SmartConfig");
    
    // 注册SmartConfig事件处理器
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        SC_EVENT, ESP_EVENT_ANY_ID, &SmartConfigEventHandler, this, &sc_event_handler_));
    
    // 启动SmartConfig
    smartconfig_start_config_t cfg = SMARTCONFIG_START_CONFIG_DEFAULT();
    esp_err_t ret = esp_smartconfig_start(&cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start SmartConfig: %s", esp_err_to_name(ret));
        esp_event_handler_instance_unregister(SC_EVENT, ESP_EVENT_ANY_ID, sc_event_handler_);
        sc_event_handler_ = nullptr;
        return false;
    }
    
    smartconfig_active_ = true;
    UpdateState(WifiState::SMARTCONFIG);
    stats_.smartconfig_count++;
    ESP_LOGI(TAG, "SmartConfig started successfully");
    return true;
}

void WifiManager::StopSmartConfig() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!smartconfig_active_) {
        return;
    }
    
    ESP_LOGI(TAG, "Stopping SmartConfig");
    
    esp_smartconfig_stop();
    
    if (sc_event_handler_) {
        esp_event_handler_instance_unregister(SC_EVENT, ESP_EVENT_ANY_ID, sc_event_handler_);
        sc_event_handler_ = nullptr;
    }
    
    smartconfig_active_ = false;
    UpdateState(WifiState::IDLE);
    ESP_LOGI(TAG, "SmartConfig stopped");
}

bool WifiManager::IsSmartConfigRunning() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return smartconfig_active_;
}

WifiManager::WifiStats WifiManager::GetStats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return stats_;
}

void WifiManager::ResetStats() {
    std::lock_guard<std::mutex> lock(mutex_);
    memset(&stats_, 0, sizeof(stats_));
}

// 内部方法实现将在下一个文件中继续...