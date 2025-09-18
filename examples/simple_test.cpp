#include "../nano_client.h"
#include <iostream>
#include <thread>
#include <chrono>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#endif

/**
 * 简单的nano协议连接测试
 * 只测试基本的连接和握手功能
 * 
 * 用法: simple_test [host] [port]
 * 默认: simple_test 127.0.0.1 3250
 */
int main(int argc, char* argv[]) {
#ifdef _WIN32
    // 设置Windows控制台UTF-8编码
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    // 解析命令行参数
    std::string host = "127.0.0.1";
    uint16_t port = 3250;
    
    if (argc >= 2) {
        host = argv[1];
    }
    if (argc >= 3) {
        port = static_cast<uint16_t>(std::stoi(argv[2]));
    }
    
    std::cout << "简单nano协议连接测试" << std::endl;
    std::cout << "目标服务器: " << host << ":" << port << std::endl;
    
    // 创建客户端
    NanoClient client;
    
    // 设置连接状态回调
    bool connected = false;
    client.setConnectCallback([&connected]() {
        std::cout << "连接成功" << std::endl;
        connected = true;
    });
    
    client.setDisconnectCallback([&connected]() {
        std::cout << "连接断开" << std::endl;
        connected = false;
    });
    
    client.setErrorCallback([](const std::string& error) {
        std::cout << "错误: " << error << std::endl;
    });
    
    // 尝试连接
    std::cout << "正在连接..." << std::endl;
    if (!client.connect(host, port)) {
        std::cout << "连接失败" << std::endl;
        return 1;
    }
    
    // 启动网络线程
    client.run();
    
    // 等待连接建立
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    if (connected) {
        std::cout << "nano协议握手成功!" << std::endl;
        
        // 发送一个简单的请求测试
        BasicRequest req;
        req.data = "simple test";
        
        client.request<BasicRequest, BasicResponse>("test.simple", req, 
            [](const BasicResponse& response) {
                std::cout << "收到响应: " << response.message << std::endl;
            });
        
        // 等待响应
        std::this_thread::sleep_for(std::chrono::seconds(3));
    } else {
        std::cout << "连接未建立" << std::endl;
    }
    
    // 清理
    client.stop();
    client.disconnect();
    
    std::cout << "测试完成" << std::endl;
    return 0;
}
