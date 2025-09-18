#include "nano_client.h"
#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#endif

int main() {
#ifdef _WIN32
    // 设置Windows控制台UTF-8编码
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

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