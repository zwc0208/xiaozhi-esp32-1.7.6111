#include "wifi_manager.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cassert>
#include <string>

static const char* TAG = "WiFiManagerTest";

using namespace xiaozhi;

// 测试用的WiFi网络信息
static const char* TEST_SSID = "TestNetwork";
static const char* TEST_PASSWORD = "TestPassword123";

// 测试状态变量
static bool test_passed = true;
static WifiState last_state = WifiState::IDLE;
static std::string last_info;

// WiFi事件回调函数
void test_wifi_event_callback(WifiState state, const std::string& info) {
    ESP_LOGI(TAG, "WiFi状态变化: %d -> %s", static_cast<int>(state), info.c_str());
    last_state = state;
    last_info = info;
}

// 扫描结果回调函数
void test_scan_callback(const std::vector<WifiNetworkInfo>& networks) {
    ESP_LOGI(TAG, "扫描完成，发现 %d 个网络:", networks.size());
    for (const auto& network : networks) {
        ESP_LOGI(TAG, "  SSID: %s, RSSI: %d, 信道: %d, 加密: %d", 
                 network.ssid.c_str(), network.rssi, network.channel, network.auth_mode);
    }
}

// 连接结果回调函数
void test_connect_callback(bool success, const std::string& message) {
    ESP_LOGI(TAG, "连接结果: %s - %s", success ? "成功" : "失败", message.c_str());
}

// 基本功能测试
bool test_basic_functionality() {
    ESP_LOGI(TAG, "开始基本功能测试...");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 测试初始化
    WifiConfig config;
    config.device_name_prefix = "TestDevice";
    config.auto_reconnect = false;  // 测试时禁用自动重连
    config.max_retry_count = 1;
    
    if (!wifi.Initialize(config)) {
        ESP_LOGE(TAG, "初始化失败");
        return false;
    }
    
    // 设置回调函数
    wifi.SetEventCallback(test_wifi_event_callback);
    wifi.SetScanCallback(test_scan_callback);
    wifi.SetConnectCallback(test_connect_callback);
    
    // 测试启动
    if (!wifi.Start()) {
        ESP_LOGE(TAG, "启动失败");
        return false;
    }
    
    // 等待状态稳定
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // 检查初始状态
    if (wifi.GetState() != WifiState::IDLE) {
        ESP_LOGE(TAG, "初始状态错误: %d", static_cast<int>(wifi.GetState()));
        return false;
    }
    
    ESP_LOGI(TAG, "基本功能测试通过");
    return true;
}

// 扫描功能测试
bool test_scan_functionality() {
    ESP_LOGI(TAG, "开始扫描功能测试...");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 开始扫描
    if (!wifi.StartScan()) {
        ESP_LOGE(TAG, "启动扫描失败");
        return false;
    }
    
    // 等待扫描完成
    int timeout = 15;  // 15秒超时
    while (wifi.GetState() == WifiState::SCANNING && timeout > 0) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        timeout--;
    }
    
    if (timeout == 0) {
        ESP_LOGE(TAG, "扫描超时");
        wifi.StopScan();
        return false;
    }
    
    // 获取扫描结果
    auto networks = wifi.GetScannedNetworks();
    ESP_LOGI(TAG, "扫描到 %d 个网络", networks.size());
    
    // 验证扫描结果
    if (networks.empty()) {
        ESP_LOGW(TAG, "未扫描到任何网络，这可能是正常的");
    }
    
    ESP_LOGI(TAG, "扫描功能测试通过");
    return true;
}

// 配网模式测试
bool test_config_mode() {
    ESP_LOGI(TAG, "开始配网模式测试...");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 启动配网模式
    if (!wifi.StartConfigMode()) {
        ESP_LOGE(TAG, "启动配网模式失败");
        return false;
    }
    
    // 等待配网模式启动
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // 检查状态
    if (wifi.GetState() != WifiState::CONFIG_MODE) {
        ESP_LOGE(TAG, "配网模式状态错误: %d", static_cast<int>(wifi.GetState()));
        return false;
    }
    
    // 检查配网信息
    std::string ssid = wifi.GetConfigModeSSID();
    std::string url = wifi.GetConfigModeURL();
    
    if (ssid.empty() || url.empty()) {
        ESP_LOGE(TAG, "配网信息为空");
        return false;
    }
    
    ESP_LOGI(TAG, "配网SSID: %s", ssid.c_str());
    ESP_LOGI(TAG, "配网URL: %s", url.c_str());
    
    // 停止配网模式
    if (!wifi.StopConfigMode()) {
        ESP_LOGE(TAG, "停止配网模式失败");
        return false;
    }
    
    // 等待状态恢复
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    ESP_LOGI(TAG, "配网模式测试通过");
    return true;
}

// 网络管理测试
bool test_network_management() {
    ESP_LOGI(TAG, "开始网络管理测试...");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 清空所有网络
    wifi.ClearAllNetworks();
    
    // 检查网络列表为空
    auto networks = wifi.GetSavedNetworks();
    if (!networks.empty()) {
        ESP_LOGE(TAG, "清空网络后列表不为空");
        return false;
    }
    
    // 保存测试网络
    if (!wifi.SaveNetwork(TEST_SSID, TEST_PASSWORD)) {
        ESP_LOGE(TAG, "保存网络失败");
        return false;
    }
    
    // 检查网络已保存
    networks = wifi.GetSavedNetworks();
    if (networks.size() != 1 || networks[0].ssid != TEST_SSID) {
        ESP_LOGE(TAG, "保存的网络信息错误");
        return false;
    }
    
    // 设置为默认网络
    if (!wifi.SetDefaultNetwork(TEST_SSID)) {
        ESP_LOGE(TAG, "设置默认网络失败");
        return false;
    }
    
    // 删除网络
    if (!wifi.RemoveNetwork(TEST_SSID)) {
        ESP_LOGE(TAG, "删除网络失败");
        return false;
    }
    
    // 检查网络已删除
    networks = wifi.GetSavedNetworks();
    if (!networks.empty()) {
        ESP_LOGE(TAG, "删除网络后列表不为空");
        return false;
    }
    
    ESP_LOGI(TAG, "网络管理测试通过");
    return true;
}

// 配置管理测试
bool test_config_management() {
    ESP_LOGI(TAG, "开始配置管理测试...");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 获取当前配置
    WifiConfig config = wifi.GetConfig();
    std::string original_prefix = config.device_name_prefix;
    
    // 修改配置
    config.device_name_prefix = "ModifiedDevice";
    config.max_retry_count = 5;
    
    if (!wifi.SetConfig(config)) {
        ESP_LOGE(TAG, "设置配置失败");
        return false;
    }
    
    // 验证配置已更新
    WifiConfig new_config = wifi.GetConfig();
    if (new_config.device_name_prefix != "ModifiedDevice" || 
        new_config.max_retry_count != 5) {
        ESP_LOGE(TAG, "配置更新失败");
        return false;
    }
    
    // 恢复原始配置
    config.device_name_prefix = original_prefix;
    wifi.SetConfig(config);
    
    ESP_LOGI(TAG, "配置管理测试通过");
    return true;
}

// JSON接口测试
bool test_json_interface() {
    ESP_LOGI(TAG, "开始JSON接口测试...");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 测试状态JSON
    std::string status_json = wifi.GetStatusJSON();
    if (status_json.empty()) {
        ESP_LOGE(TAG, "状态JSON为空");
        return false;
    }
    ESP_LOGI(TAG, "状态JSON: %s", status_json.c_str());
    
    // 测试网络JSON
    std::string networks_json = wifi.GetNetworksJSON();
    if (networks_json.empty()) {
        ESP_LOGE(TAG, "网络JSON为空");
        return false;
    }
    ESP_LOGI(TAG, "网络JSON: %s", networks_json.c_str());
    
    // 测试配置JSON
    std::string config_json = wifi.GetConfigJSON();
    if (config_json.empty()) {
        ESP_LOGE(TAG, "配置JSON为空");
        return false;
    }
    ESP_LOGI(TAG, "配置JSON: %s", config_json.c_str());
    
    ESP_LOGI(TAG, "JSON接口测试通过");
    return true;
}

// 统计信息测试
bool test_statistics() {
    ESP_LOGI(TAG, "开始统计信息测试...");
    
    WifiManager& wifi = WifiManager::GetInstance();
    
    // 重置统计信息
    wifi.ResetStats();
    
    // 获取统计信息
    WifiStats stats = wifi.GetStats();
    
    // 验证统计信息已重置
    if (stats.total_connections != 0 || stats.scan_count != 0) {
        ESP_LOGE(TAG, "统计信息重置失败");
        return false;
    }
    
    // 执行一次扫描来更新统计信息
    wifi.StartScan();
    vTaskDelay(pdMS_TO_TICKS(3000));
    
    // 获取更新后的统计信息
    stats = wifi.GetStats();
    if (stats.scan_count == 0) {
        ESP_LOGE(TAG, "扫描统计未更新");
        return false;
    }
    
    ESP_LOGI(TAG, "统计信息测试通过");
    return true;
}

// 运行所有测试
void run_all_tests() {
    ESP_LOGI(TAG, "开始WiFi管理器测试套件...");
    
    bool all_passed = true;
    
    // 运行各项测试
    all_passed &= test_basic_functionality();
    all_passed &= test_scan_functionality();
    all_passed &= test_config_mode();
    all_passed &= test_network_management();
    all_passed &= test_config_management();
    all_passed &= test_json_interface();
    all_passed &= test_statistics();
    
    // 清理
    WifiManager& wifi = WifiManager::GetInstance();
    wifi.Stop();
    wifi.Deinitialize();
    
    // 输出测试结果
    if (all_passed) {
        ESP_LOGI(TAG, "所有测试通过！✓");
    } else {
        ESP_LOGE(TAG, "部分测试失败！✗");
    }
    
    test_passed = all_passed;
}

// 测试任务
extern "C" void wifi_manager_test_task(void* pvParameters) {
    // 等待系统初始化完成
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    run_all_tests();
    
    // 测试完成，删除任务
    vTaskDelete(NULL);
}

// 启动测试
extern "C" void start_wifi_manager_tests() {
    xTaskCreate(wifi_manager_test_task, "wifi_test", 8192, NULL, 5, NULL);
}

// 检查测试结果
extern "C" bool wifi_manager_tests_passed() {
    return test_passed;
}