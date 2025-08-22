// WiFi管理器实现文件的第二部分 - 内部方法和事件处理
#include "wifi_manager.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "cJSON.h"

using namespace xiaozhi;

static const char* TAG = "WifiManager";

// JSON接口实现
std::string WifiManager::GetStatusJSON() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    cJSON* json = cJSON_CreateObject();
    
    // 基本状态
    const char* state_str = "unknown";
    switch (current_state_) {
        case WifiState::IDLE: state_str = "idle"; break;
        case WifiState::SCANNING: state_str = "scanning"; break;
        case WifiState::CONNECTING: state_str = "connecting"; break;
        case WifiState::CONNECTED: state_str = "connected"; break;
        case WifiState::DISCONNECTED: state_str = "disconnected"; break;
        case WifiState::CONFIG_MODE: state_str = "config_mode"; break;
        case WifiState::SMARTCONFIG: state_str = "smartconfig"; break;
        case WifiState::ERROR: state_str = "error"; break;
    }
    
    cJSON_AddStringToObject(json, "state", state_str);
    cJSON_AddStringToObject(json, "ssid", connected_ssid_.c_str());
    cJSON_AddStringToObject(json, "ip", connected_ip_.c_str());
    cJSON_AddNumberToObject(json, "rssi", connected_rssi_);
    cJSON_AddNumberToObject(json, "channel", connected_channel_);
    cJSON_AddStringToObject(json, "mac", GetMACAddress().c_str());
    cJSON_AddBoolToObject(json, "config_mode", config_mode_active_);
    cJSON_AddBoolToObject(json, "smartconfig", smartconfig_active_);
    
    // 统计信息
    cJSON* stats_json = cJSON_CreateObject();
    cJSON_AddNumberToObject(stats_json, "total_connections", stats_.total_connections);
    cJSON_AddNumberToObject(stats_json, "successful_connections", stats_.successful_connections);
    cJSON_AddNumberToObject(stats_json, "failed_connections", stats_.failed_connections);
    cJSON_AddNumberToObject(stats_json, "disconnections", stats_.disconnections);
    cJSON_AddNumberToObject(stats_json, "scan_count", stats_.scan_count);
    cJSON_AddNumberToObject(stats_json, "config_mode_count", stats_.config_mode_count);
    cJSON_AddNumberToObject(stats_json, "smartconfig_count", stats_.smartconfig_count);
    cJSON_AddNumberToObject(stats_json, "total_connected_time", (double)stats_.total_connected_time);
    cJSON_AddNumberToObject(stats_json, "last_connected_time", (double)stats_.last_connected_time);
    cJSON_AddItemToObject(json, "stats", stats_json);
    
    char* json_string = cJSON_Print(json);
    std::string result(json_string);
    free(json_string);
    cJSON_Delete(json);
    
    return result;
}

std::string WifiManager::GetNetworksJSON() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    cJSON* json = cJSON_CreateObject();
    
    // 扫描到的网络
    cJSON* scanned_array = cJSON_CreateArray();
    for (const auto& network : scanned_networks_) {
        cJSON* network_json = cJSON_CreateObject();
        cJSON_AddStringToObject(network_json, "ssid", network.ssid.c_str());
        cJSON_AddNumberToObject(network_json, "rssi", network.rssi);
        cJSON_AddNumberToObject(network_json, "channel", network.channel);
        cJSON_AddNumberToObject(network_json, "auth_mode", network.auth_mode);
        cJSON_AddBoolToObject(network_json, "is_saved", network.is_saved);
        cJSON_AddItemToArray(scanned_array, network_json);
    }
    cJSON_AddItemToObject(json, "scanned", scanned_array);
    
    // 已保存的网络
    cJSON* saved_array = cJSON_CreateArray();
    for (const auto& network : saved_networks_) {
        cJSON* network_json = cJSON_CreateObject();
        cJSON_AddStringToObject(network_json, "ssid", network.ssid.c_str());
        cJSON_AddNumberToObject(network_json, "rssi", network.rssi);
        cJSON_AddNumberToObject(network_json, "channel", network.channel);
        cJSON_AddNumberToObject(network_json, "auth_mode", network.auth_mode);
        cJSON_AddItemToArray(saved_array, network_json);
    }
    cJSON_AddItemToObject(json, "saved", saved_array);
    
    char* json_string = cJSON_Print(json);
    std::string result(json_string);
    free(json_string);
    cJSON_Delete(json);
    
    return result;
}

std::string WifiManager::GetConfigJSON() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    cJSON* json = cJSON_CreateObject();
    
    cJSON_AddStringToObject(json, "device_name_prefix", config_.device_name_prefix.c_str());
    cJSON_AddStringToObject(json, "language", config_.language.c_str());
    cJSON_AddNumberToObject(json, "max_retry_count", config_.max_retry_count);
    cJSON_AddNumberToObject(json, "scan_interval_ms", config_.scan_interval_ms);
    cJSON_AddNumberToObject(json, "connect_timeout_ms", config_.connect_timeout_ms);
    cJSON_AddBoolToObject(json, "auto_reconnect", config_.auto_reconnect);
    cJSON_AddBoolToObject(json, "remember_bssid", config_.remember_bssid);
    cJSON_AddNumberToObject(json, "max_tx_power", config_.max_tx_power);
    cJSON_AddBoolToObject(json, "enable_power_save", config_.enable_power_save);
    
    char* json_string = cJSON_Print(json);
    std::string result(json_string);
    free(json_string);
    cJSON_Delete(json);
    
    return result;
}

bool WifiManager::SetConfigFromJSON(const std::string& json_str) {
    cJSON* json = cJSON_Parse(json_str.c_str());
    if (!json) {
        ESP_LOGE(TAG, "Invalid JSON format");
        return false;
    }
    
    std::lock_guard<std::mutex> lock(mutex_);
    
    cJSON* item;
    
    if ((item = cJSON_GetObjectItem(json, "device_name_prefix")) && cJSON_IsString(item)) {
        config_.device_name_prefix = item->valuestring;
    }
    
    if ((item = cJSON_GetObjectItem(json, "language")) && cJSON_IsString(item)) {
        config_.language = item->valuestring;
    }
    
    if ((item = cJSON_GetObjectItem(json, "max_retry_count")) && cJSON_IsNumber(item)) {
        config_.max_retry_count = item->valueint;
    }
    
    if ((item = cJSON_GetObjectItem(json, "scan_interval_ms")) && cJSON_IsNumber(item)) {
        config_.scan_interval_ms = item->valueint;
    }
    
    if ((item = cJSON_GetObjectItem(json, "connect_timeout_ms")) && cJSON_IsNumber(item)) {
        config_.connect_timeout_ms = item->valueint;
    }
    
    if ((item = cJSON_GetObjectItem(json, "auto_reconnect")) && cJSON_IsBool(item)) {
        config_.auto_reconnect = cJSON_IsTrue(item);
    }
    
    if ((item = cJSON_GetObjectItem(json, "remember_bssid")) && cJSON_IsBool(item)) {
        config_.remember_bssid = cJSON_IsTrue(item);
    }
    
    if ((item = cJSON_GetObjectItem(json, "max_tx_power")) && cJSON_IsNumber(item)) {
        config_.max_tx_power = item->valueint;
    }
    
    if ((item = cJSON_GetObjectItem(json, "enable_power_save")) && cJSON_IsBool(item)) {
        config_.enable_power_save = cJSON_IsTrue(item);
    }
    
    cJSON_Delete(json);
    SaveConfigToNVS();
    
    return true;
}

// 内部方法实现
void WifiManager::UpdateState(WifiState new_state, const std::string& info) {
    if (current_state_ != new_state) {
        ESP_LOGI(TAG, "State changed: %d -> %d (%s)", 
                 (int)current_state_, (int)new_state, info.c_str());
        current_state_ = new_state;
        
        if (event_callback_) {
            event_callback_(new_state, info);
        }
    }
}

void WifiManager::LoadSavedNetworks() {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to open NVS for reading networks: %s", esp_err_to_name(err));
        return;
    }
    
    size_t required_size = 0;
    err = nvs_get_blob(nvs_handle, NVS_NETWORKS_KEY, nullptr, &required_size);
    if (err == ESP_OK && required_size > 0) {
        char* networks_data = (char*)malloc(required_size);
        if (networks_data) {
            err = nvs_get_blob(nvs_handle, NVS_NETWORKS_KEY, networks_data, &required_size);
            if (err == ESP_OK) {
                // 解析JSON格式的网络列表
                cJSON* json = cJSON_Parse(networks_data);
                if (json && cJSON_IsArray(json)) {
                    saved_networks_.clear();
                    
                    cJSON* network_json;
                    cJSON_ArrayForEach(network_json, json) {
                        cJSON* ssid_item = cJSON_GetObjectItem(network_json, "ssid");
                        cJSON* password_item = cJSON_GetObjectItem(network_json, "password");
                        
                        if (cJSON_IsString(ssid_item) && cJSON_IsString(password_item)) {
                            WifiNetworkInfo network;
                            network.ssid = ssid_item->valuestring;
                            network.password = password_item->valuestring;
                            network.is_saved = true;
                            
                            // 可选字段
                            cJSON* rssi_item = cJSON_GetObjectItem(network_json, "rssi");
                            if (cJSON_IsNumber(rssi_item)) {
                                network.rssi = rssi_item->valueint;
                            }
                            
                            cJSON* channel_item = cJSON_GetObjectItem(network_json, "channel");
                            if (cJSON_IsNumber(channel_item)) {
                                network.channel = channel_item->valueint;
                            }
                            
                            cJSON* auth_mode_item = cJSON_GetObjectItem(network_json, "auth_mode");
                            if (cJSON_IsNumber(auth_mode_item)) {
                                network.auth_mode = (wifi_auth_mode_t)auth_mode_item->valueint;
                            }
                            
                            cJSON* bssid_item = cJSON_GetObjectItem(network_json, "bssid");
                            if (cJSON_IsString(bssid_item)) {
                                // 解析BSSID字符串 (格式: "aa:bb:cc:dd:ee:ff")
                                std::string bssid_str = bssid_item->valuestring;
                                if (bssid_str.length() == 17) {
                                    for (int i = 0; i < 6; i++) {
                                        std::string byte_str = bssid_str.substr(i * 3, 2);
                                        network.bssid[i] = (uint8_t)strtol(byte_str.c_str(), nullptr, 16);
                                    }
                                }
                            }
                            
                            saved_networks_.push_back(network);
                        }
                    }
                    
                    ESP_LOGI(TAG, "Loaded %d saved networks", saved_networks_.size());
                }
                cJSON_Delete(json);
            }
            free(networks_data);
        }
    }
    
    nvs_close(nvs_handle);
}

void WifiManager::SaveNetworksToNVS() {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS for writing networks: %s", esp_err_to_name(err));
        return;
    }
    
    // 创建JSON格式的网络列表
    cJSON* json = cJSON_CreateArray();
    
    for (const auto& network : saved_networks_) {
        cJSON* network_json = cJSON_CreateObject();
        cJSON_AddStringToObject(network_json, "ssid", network.ssid.c_str());
        cJSON_AddStringToObject(network_json, "password", network.password.c_str());
        cJSON_AddNumberToObject(network_json, "rssi", network.rssi);
        cJSON_AddNumberToObject(network_json, "channel", network.channel);
        cJSON_AddNumberToObject(network_json, "auth_mode", network.auth_mode);
        
        // BSSID转换为字符串
        std::stringstream bssid_ss;
        for (int i = 0; i < 6; i++) {
            if (i > 0) bssid_ss << ":";
            bssid_ss << std::hex << std::setw(2) << std::setfill('0') << (int)network.bssid[i];
        }
        cJSON_AddStringToObject(network_json, "bssid", bssid_ss.str().c_str());
        
        cJSON_AddItemToArray(json, network_json);
    }
    
    char* json_string = cJSON_Print(json);
    if (json_string) {
        err = nvs_set_blob(nvs_handle, NVS_NETWORKS_KEY, json_string, strlen(json_string) + 1);
        if (err == ESP_OK) {
            nvs_commit(nvs_handle);
            ESP_LOGI(TAG, "Saved %d networks to NVS", saved_networks_.size());
        } else {
            ESP_LOGE(TAG, "Failed to save networks to NVS: %s", esp_err_to_name(err));
        }
        free(json_string);
    }
    
    cJSON_Delete(json);
    nvs_close(nvs_handle);
}

void WifiManager::LoadConfigFromNVS() {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to open NVS for reading config: %s", esp_err_to_name(err));
        return;
    }
    
    size_t required_size = 0;
    err = nvs_get_blob(nvs_handle, NVS_CONFIG_KEY, nullptr, &required_size);
    if (err == ESP_OK && required_size > 0) {
        char* config_data = (char*)malloc(required_size);
        if (config_data) {
            err = nvs_get_blob(nvs_handle, NVS_CONFIG_KEY, config_data, &required_size);
            if (err == ESP_OK) {
                SetConfigFromJSON(std::string(config_data));
                ESP_LOGI(TAG, "Loaded config from NVS");
            }
            free(config_data);
        }
    }
    
    nvs_close(nvs_handle);
}

void WifiManager::SaveConfigToNVS() {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS for writing config: %s", esp_err_to_name(err));
        return;
    }
    
    std::string config_json = GetConfigJSON();
    err = nvs_set_blob(nvs_handle, NVS_CONFIG_KEY, config_json.c_str(), config_json.length() + 1);
    if (err == ESP_OK) {
        nvs_commit(nvs_handle);
        ESP_LOGI(TAG, "Saved config to NVS");
    } else {
        ESP_LOGE(TAG, "Failed to save config to NVS: %s", esp_err_to_name(err));
    }
    
    nvs_close(nvs_handle);
}

// 事件处理器
void WifiManager::WifiEventHandler(void* arg, esp_event_base_t event_base, 
                                  int32_t event_id, void* event_data) {
    WifiManager* manager = static_cast<WifiManager*>(arg);
    
    switch (event_id) {
        case WIFI_EVENT_STA_START:
            ESP_LOGI(TAG, "WiFi station started");
            break;
            
        case WIFI_EVENT_STA_CONNECTED: {
            wifi_event_sta_connected_t* event = (wifi_event_sta_connected_t*)event_data;
            ESP_LOGI(TAG, "Connected to AP SSID:%s channel:%d", 
                     event->ssid, event->channel);
            
            std::lock_guard<std::mutex> lock(manager->mutex_);
            manager->connected_channel_ = event->channel;
            manager->connected_ssid_ = (char*)event->ssid;
            
            // 保存BSSID信息
            if (manager->config_.remember_bssid) {
                auto* network = manager->FindSavedNetwork(manager->connected_ssid_);
                if (network) {
                    memcpy(network->bssid, event->bssid, 6);
                    network->channel = event->channel;
                    manager->SaveNetworksToNVS();
                }
            }
            break;
        }
        
        case WIFI_EVENT_STA_DISCONNECTED: {
            wifi_event_sta_disconnected_t* event = (wifi_event_sta_disconnected_t*)event_data;
            ESP_LOGI(TAG, "Disconnected from AP SSID:%s, reason:%d", 
                     event->ssid, event->reason);
            
            std::lock_guard<std::mutex> lock(manager->mutex_);
            manager->connected_ip_.clear();
            manager->connected_rssi_ = 0;
            manager->connected_channel_ = 0;
            
            if (manager->current_state_ == WifiState::CONNECTING || 
                manager->current_state_ == WifiState::CONNECTED) {
                
                if (manager->config_.auto_reconnect && !manager->config_mode_active_) {
                    // 启动重连定时器
                    esp_timer_start_once(manager->reconnect_timer_, 5000000);  // 5秒后重连
                    manager->UpdateState(WifiState::DISCONNECTED, "Reconnecting...");
                } else {
                    manager->UpdateState(WifiState::DISCONNECTED, "Disconnected");
                }
            }
            
            if (manager->connect_callback_) {
                manager->connect_callback_(false, manager->connected_ssid_, "");
            }
            break;
        }
        
        case WIFI_EVENT_SCAN_DONE: {
            ESP_LOGI(TAG, "WiFi scan completed");
            
            uint16_t ap_count = 0;
            esp_wifi_scan_get_ap_num(&ap_count);
            
            if (ap_count > 0) {
                wifi_ap_record_t* ap_records = (wifi_ap_record_t*)malloc(ap_count * sizeof(wifi_ap_record_t));
                if (ap_records) {
                    esp_wifi_scan_get_ap_records(&ap_count, ap_records);
                    
                    std::lock_guard<std::mutex> lock(manager->mutex_);
                    manager->scanned_networks_.clear();
                    
                    for (int i = 0; i < ap_count; i++) {
                        WifiNetworkInfo network;
                        network.ssid = (char*)ap_records[i].ssid;
                        network.rssi = ap_records[i].rssi;
                        network.channel = ap_records[i].primary;
                        network.auth_mode = ap_records[i].authmode;
                        memcpy(network.bssid, ap_records[i].bssid, 6);
                        
                        // 检查是否为已保存的网络
                        network.is_saved = (manager->FindSavedNetwork(network.ssid) != nullptr);
                        
                        manager->scanned_networks_.push_back(network);
                    }
                    
                    // 按RSSI排序
                    manager->SortNetworksByRSSI(manager->scanned_networks_);
                    
                    ESP_LOGI(TAG, "Found %d networks", ap_count);
                    
                    if (manager->scan_callback_) {
                        manager->scan_callback_(manager->scanned_networks_);
                    }
                    
                    free(ap_records);
                }
            }
            
            if (manager->current_state_ == WifiState::SCANNING) {
                manager->UpdateState(WifiState::IDLE);
            }
            
            // 启动下一次扫描
            if (manager->scan_timer_ && manager->config_.scan_interval_ms > 0) {
                esp_timer_start_once(manager->scan_timer_, 
                                   manager->config_.scan_interval_ms * 1000);
            }
            break;
        }
        
        default:
            break;
    }
}

void WifiManager::IPEventHandler(void* arg, esp_event_base_t event_base, 
                                int32_t event_id, void* event_data) {
    WifiManager* manager = static_cast<WifiManager*>(arg);
    
    if (event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*)event_data;
        ESP_LOGI(TAG, "Got IP address: " IPSTR, IP2STR(&event->ip_info.ip));
        
        std::lock_guard<std::mutex> lock(manager->mutex_);
        
        // 保存IP地址
        char ip_str[16];
        snprintf(ip_str, sizeof(ip_str), IPSTR, IP2STR(&event->ip_info.ip));
        manager->connected_ip_ = ip_str;
        
        // 获取RSSI
        wifi_ap_record_t ap_info;
        if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
            manager->connected_rssi_ = ap_info.rssi;
        }
        
        manager->UpdateState(WifiState::CONNECTED, manager->connected_ssid_);
        
        // 保存网络到已保存列表
        manager->SaveNetwork(manager->connected_ssid_, manager->connecting_password_);
        
        if (manager->connect_callback_) {
            manager->connect_callback_(true, manager->connected_ssid_, manager->connected_ip_);
        }
        
        // 停止重连定时器
        if (manager->reconnect_timer_) {
            esp_timer_stop(manager->reconnect_timer_);
        }
    }
}

void WifiManager::SmartConfigEventHandler(void* arg, esp_event_base_t event_base, 
                                         int32_t event_id, void* event_data) {
    WifiManager* manager = static_cast<WifiManager*>(arg);
    
    switch (event_id) {
        case SC_EVENT_SCAN_DONE:
            ESP_LOGI(TAG, "SmartConfig scan done");
            break;
            
        case SC_EVENT_FOUND_CHANNEL:
            ESP_LOGI(TAG, "SmartConfig found channel");
            break;
            
        case SC_EVENT_GOT_SSID_PSWD: {
            ESP_LOGI(TAG, "SmartConfig got SSID and password");
            
            smartconfig_event_got_ssid_pswd_t* evt = (smartconfig_event_got_ssid_pswd_t*)event_data;
            
            std::string ssid((char*)evt->ssid);
            std::string password((char*)evt->password);
            
            ESP_LOGI(TAG, "SmartConfig SSID:%s", ssid.c_str());
            
            // 连接到获取的网络
            manager->ConnectToNetwork(ssid, password);
            break;
        }
        
        case SC_EVENT_SEND_ACK_DONE:
            ESP_LOGI(TAG, "SmartConfig send ACK done");
            manager->StopSmartConfig();
            break;
            
        default:
            break;
    }
}

// 定时器回调
void WifiManager::ScanTimerCallback(void* arg) {
    WifiManager* manager = static_cast<WifiManager*>(arg);
    
    if (manager->started_ && !manager->config_mode_active_ && 
        manager->current_state_ != WifiState::CONNECTING) {
        manager->StartScan();
    }
}

void WifiManager::ReconnectTimerCallback(void* arg) {
    WifiManager* manager = static_cast<WifiManager*>(arg);
    
    if (manager->started_ && !manager->config_mode_active_ && 
        manager->current_state_ == WifiState::DISCONNECTED) {
        ESP_LOGI(TAG, "Attempting to reconnect...");
        manager->ConnectToSavedNetwork();
    }
}

// 网络操作方法
bool WifiManager::StartWifiStation() {
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    return true;
}

void WifiManager::StopWifiStation() {
    // WiFi停止在Stop()方法中处理
}

bool WifiManager::StartWifiAP() {
    // 创建AP网络接口
    if (!ap_netif_) {
        ap_netif_ = esp_netif_create_default_wifi_ap();
    }
    
    // 设置AP的IP地址
    esp_netif_ip_info_t ip_info;
    IP4_ADDR(&ip_info.ip, 192, 168, 4, 1);
    IP4_ADDR(&ip_info.gw, 192, 168, 4, 1);
    IP4_ADDR(&ip_info.netmask, 255, 255, 255, 0);
    esp_netif_dhcps_stop(ap_netif_);
    esp_netif_set_ip_info(ap_netif_, &ip_info);
    esp_netif_dhcps_start(ap_netif_);
    
    // 配置AP
    wifi_config_t wifi_config = {};
    std::string ssid = GenerateDeviceSSID();
    strncpy((char*)wifi_config.ap.ssid, ssid.c_str(), sizeof(wifi_config.ap.ssid) - 1);
    wifi_config.ap.ssid_len = ssid.length();
    wifi_config.ap.max_connection = 4;
    wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    
    ESP_LOGI(TAG, "WiFi AP started with SSID: %s", ssid.c_str());
    return true;
}

void WifiManager::StopWifiAP() {
    if (ap_netif_) {
        esp_netif_destroy(ap_netif_);
        ap_netif_ = nullptr;
    }
    
    esp_wifi_set_mode(WIFI_MODE_STA);
}

// 配网服务器方法（简化实现，实际需要完整的HTTP服务器）
bool WifiManager::StartConfigServer() {
    // 这里应该实现完整的HTTP服务器
    // 为了简化，我们只是标记为已启动
    config_server_handle_ = (void*)1;  // 占位符
    ESP_LOGI(TAG, "Config server started (placeholder)");
    return true;
}

void WifiManager::StopConfigServer() {
    if (config_server_handle_) {
        config_server_handle_ = nullptr;
        ESP_LOGI(TAG, "Config server stopped");
    }
}

bool WifiManager::StartDNSServer() {
    // 这里应该实现DNS服务器
    // 为了简化，我们只是标记为已启动
    dns_server_handle_ = (void*)1;  // 占位符
    ESP_LOGI(TAG, "DNS server started (placeholder)");
    return true;
}

void WifiManager::StopDNSServer() {
    if (dns_server_handle_) {
        dns_server_handle_ = nullptr;
        ESP_LOGI(TAG, "DNS server stopped");
    }
}

// 辅助方法
std::string WifiManager::GenerateDeviceSSID() const {
    uint8_t mac[6];
    esp_wifi_get_mac(WIFI_IF_AP, mac);
    
    char ssid[32];
    snprintf(ssid, sizeof(ssid), "%s-%02X%02X", 
             config_.device_name_prefix.c_str(), mac[4], mac[5]);
    
    return std::string(ssid);
}

bool WifiManager::IsValidSSID(const std::string& ssid) const {
    return !ssid.empty() && ssid.length() <= 32;
}

bool WifiManager::IsValidPassword(const std::string& password) const {
    return password.length() >= 8 && password.length() <= 64;
}

WifiNetworkInfo* WifiManager::FindSavedNetwork(const std::string& ssid) {
    auto it = std::find_if(saved_networks_.begin(), saved_networks_.end(),
        [&ssid](const WifiNetworkInfo& network) {
            return network.ssid == ssid;
        });
    
    return (it != saved_networks_.end()) ? &(*it) : nullptr;
}

void WifiManager::SortNetworksByRSSI(std::vector<WifiNetworkInfo>& networks) {
    std::sort(networks.begin(), networks.end(),
        [](const WifiNetworkInfo& a, const WifiNetworkInfo& b) {
            return a.rssi > b.rssi;  // 按RSSI降序排列
        });
}