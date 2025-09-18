#include "nano_client.h"
#include <iostream>
#include <string>
#include <thread>
#include <chrono>

int main() {
    std::cout << "nano协议客户端" << std::endl;
    
    // 创建客户端实例
    NanoClient client;
    
    // 设置基本回调
    client.setConnectCallback([]() {
        std::cout << "连接成功" << std::endl;
    });
    
    client.setErrorCallback([](const std::string& error) {
        std::cout << "错误: " << error << std::endl;
    });
    
    // 连接到服务器
    if (!client.connect("127.0.0.1", 3250)) {
        std::cout << "连接失败" << std::endl;
        return 1;
    }
    
    // 启动客户端
    client.run();
    
    // 运行5秒
    std::this_thread::sleep_for(std::chrono::seconds(5));
    
    client.stop();
    client.disconnect();
    
    return 0;
}