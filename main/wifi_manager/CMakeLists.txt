# WiFi管理器组件构建配置

# 设置组件源文件
set(COMPONENT_SRCS 
    "wifi_manager.cc"
    "wifi_manager_impl.cc"
    "wifi_integration.cc"
    "wifi_manager_test.cc"
)

# 设置组件包含目录
set(COMPONENT_INCLUDE_DIRS ".")

# 设置嵌入的HTML文件
set(COMPONENT_EMBED_FILES
    "assets/wifi_config.html"
    "assets/success.html"
)

# 设置组件依赖
set(COMPONENT_REQUIRES
    esp_wifi
    esp_netif
    esp_event
    esp_http_server
    nvs_flash
    freertos
    cjson
    esp_timer
    lwip
)

# 注册组件
idf_component_register(
    SRCS ${COMPONENT_SRCS}
    INCLUDE_DIRS ${COMPONENT_INCLUDE_DIRS}
    REQUIRES ${COMPONENT_REQUIRES}
    EMBED_FILES ${COMPONENT_EMBED_FILES}
)

# 设置编译选项
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-missing-field-initializers
)

# 设置C++标准
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD 17)
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD_REQUIRED ON)

# 添加预处理器定义
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    WIFI_MANAGER_VERSION="1.4.0"
)

# 验证必需的配置
if(NOT CONFIG_ESP_WIFI_ENABLED)
    message(FATAL_ERROR "WiFi Manager requires CONFIG_ESP_WIFI_ENABLED=y")
endif()

# 添加组件信息
message(STATUS "WiFi Manager Component v1.4.0 configured successfully")