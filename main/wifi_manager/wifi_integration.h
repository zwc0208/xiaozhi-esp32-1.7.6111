#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 初始化WiFi集成模块
 * 
 * 这个函数会创建WiFi管理任务，自动处理WiFi连接、配网等功能。
 * 应该在main函数中调用一次。
 */
void wifi_integration_init(void);

/**
 * @brief 获取WiFi管理器实例指针
 * 
 * @return void* WiFi管理器实例指针（需要转换为WifiManager*使用）
 */
void* get_wifi_manager(void);

/**
 * @brief 检查WiFi是否已连接
 * 
 * @return true WiFi已连接
 * @return false WiFi未连接
 */
bool is_wifi_connected(void);

/**
 * @brief 获取WiFi状态
 * 
 * @return int WiFi状态值
 *         0 = IDLE (空闲)
 *         1 = SCANNING (扫描中)
 *         2 = CONNECTING (连接中)
 *         3 = CONNECTED (已连接)
 *         4 = DISCONNECTED (已断开)
 *         5 = CONFIG_MODE (配网模式)
 *         6 = SMARTCONFIG (SmartConfig模式)
 *         7 = ERROR (错误状态)
 */
int get_wifi_state(void);

/**
 * @brief 获取当前连接的SSID
 * 
 * @return const char* SSID字符串，如果未连接则返回空字符串
 */
const char* get_connected_ssid(void);

/**
 * @brief 获取当前IP地址
 * 
 * @return const char* IP地址字符串，如果未连接则返回空字符串
 */
const char* get_ip_address(void);

/**
 * @brief 启动配网模式
 * 
 * 启动AP模式和Web配网服务器，用户可以连接到设备的WiFi热点进行配网。
 * 
 * @return true 启动成功
 * @return false 启动失败
 */
bool start_config_mode(void);

/**
 * @brief 停止配网模式
 * 
 * @return true 停止成功
 * @return false 停止失败
 */
bool stop_config_mode(void);

/**
 * @brief 启动SmartConfig配网
 * 
 * 启动ESP-Touch SmartConfig功能，用户可以使用手机APP进行配网。
 * 
 * @return true 启动成功
 * @return false 启动失败
 */
bool start_smart_config(void);

/**
 * @brief 停止SmartConfig配网
 * 
 * @return true 停止成功
 * @return false 停止失败
 */
bool stop_smart_config(void);

/**
 * @brief 连接到指定的WiFi网络
 * 
 * @param ssid WiFi网络名称
 * @param password WiFi密码，可以为NULL（用于开放网络）
 * @return true 连接请求已发送
 * @return false 连接请求失败
 */
bool connect_to_network(const char* ssid, const char* password);

/**
 * @brief 断开WiFi连接
 * 
 * @return true 断开成功
 * @return false 断开失败
 */
bool disconnect_wifi(void);

/**
 * @brief 获取扫描到的网络数量
 * 
 * @return int 网络数量
 */
int get_scanned_networks_count(void);

/**
 * @brief 获取扫描到的网络信息
 * 
 * @param index 网络索引（0开始）
 * @param ssid 用于存储SSID的缓冲区
 * @param ssid_len SSID缓冲区长度
 * @param rssi 用于存储信号强度的指针（可选，可为NULL）
 * @param channel 用于存储信道的指针（可选，可为NULL）
 * @param auth_mode 用于存储认证模式的指针（可选，可为NULL）
 * @return true 获取成功
 * @return false 获取失败（索引无效）
 */
bool get_scanned_network(int index, char* ssid, int ssid_len, int* rssi, int* channel, int* auth_mode);

#ifdef __cplusplus
}
#endif