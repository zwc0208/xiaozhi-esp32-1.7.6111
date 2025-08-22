#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 启动WiFi管理器测试套件
 * 
 * 这个函数会创建一个测试任务来运行所有的WiFi管理器测试。
 * 测试包括：
 * - 基本功能测试
 * - 扫描功能测试
 * - 配网模式测试
 * - 网络管理测试
 * - 配置管理测试
 * - JSON接口测试
 * - 统计信息测试
 */
void start_wifi_manager_tests(void);

/**
 * @brief 检查WiFi管理器测试是否全部通过
 * 
 * @return true 所有测试通过
 * @return false 部分测试失败
 */
bool wifi_manager_tests_passed(void);

#ifdef __cplusplus
}
#endif