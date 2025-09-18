#include "../nano_client.h"
#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <signal.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#endif

// 全局客户端实例用于信号处理
std::unique_ptr<NanoClient> g_client;

// 信号处理函数
void signalHandler(int) {
    std::cout << "\n收到退出信号，正在清理..." << std::endl;
    if (g_client) {
        g_client->stop();
        g_client->disconnect();
    }
    exit(0);
}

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
    
    std::cout << "nano协议客户端测试示例" << std::endl;
    std::cout << "目标服务器: " << host << ":" << port << std::endl;
    std::cout << "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━" << std::endl;
    
    // 注册信号处理
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    // 创建客户端实例
    g_client = std::make_unique<NanoClient>();
    auto& client = *g_client;
    
    // 设置连接回调函数
    client.setConnectCallback([]() {
        std::cout << "nano协议连接建立成功!" << std::endl;
    });
    
    client.setDisconnectCallback([]() {
        std::cout << "nano协议连接已断开" << std::endl;
    });
    
    client.setErrorCallback([](const std::string& error) {
        std::cerr << "nano协议错误: " << error << std::endl;
    });
    
    // 连接到服务器
    std::cout << "尝试连接nano服务器..." << std::endl;
    if (!client.connect(host, port)) {
        std::cerr << "连接失败，请确保nano服务器正在运行" << std::endl;
        std::cerr << "提示: 可以使用Golang nano服务器进行测试" << std::endl;
        return 1;
    }
    
    // 启动客户端网络线程
    client.run();
    
    // 等待连接稳定
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    // 测试1: 注册推送消息处理器
    std::cout << "\n注册推送消息处理器..." << std::endl;
    client.registerPushHandler("system.notify", [](const json& data) {
        std::cout << "收到系统推送: " << data.dump() << std::endl;
    });
    
    client.registerPushHandler("chat.message", [](const json& data) {
        std::cout << "收到聊天消息: " << data.dump() << std::endl;
    });
    
    // 测试2: 发送基础请求
    std::cout << "\n测试2: 发送基础请求..." << std::endl;
    BasicRequest req;
    req.data = "Hello nano protocol from C++ client";
    
    client.request<BasicRequest, BasicResponse>("test.echo", req, 
        [](const BasicResponse& response) {
            std::cout << "收到echo响应: code=" << response.code 
                      << ", message=" << response.message << std::endl;
        });
    
    // 等待响应
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    // 测试3: 发送通知消息
    std::cout << "\n测试3: 发送通知消息..." << std::endl;
    BasicRequest notifyReq;
    notifyReq.data = "C++ client notification";
    client.notify("test.notify", notifyReq);
    
    // 测试4: 发送自定义JSON请求
    std::cout << "\n测试4: 发送自定义JSON请求..." << std::endl;
    client.request<json, json>("game.ping", json{{"timestamp", std::time(nullptr)}, {"client", "cpp"}}, 
        [](const json& response) {
            std::cout << "收到ping响应: " << response.dump() << std::endl;
        });
    
    // 等待响应
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    // 测试5: 批量发送请求
    std::cout << "\n测试5: 批量发送请求..." << std::endl;
    for (int i = 0; i < 3; ++i) {
        BasicRequest batchReq;
        batchReq.data = "Batch request #" + std::to_string(i + 1);
        
        client.request<BasicRequest, BasicResponse>("test.batch", batchReq, 
            [i](const BasicResponse& response) {
                std::cout << "批量请求 #" << (i + 1) << " 响应: " 
                          << response.message << std::endl;
            });
        
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    
    // 保持客户端运行
    std::cout << "\nnano协议客户端测试运行中..." << std::endl;
    std::cout << "已测试的nano协议特性:" << std::endl;
    std::cout << "  Package层: HANDSHAKE, HEARTBEAT, DATA" << std::endl;
    std::cout << "  Message层: REQUEST, NOTIFY, RESPONSE, PUSH" << std::endl;
    std::cout << "  路由编码: 变长编码支持" << std::endl;
    std::cout << "  JSON序列化: 兼容nlohmann/json" << std::endl;
    std::cout << "  连接管理: TCP连接和nano握手" << std::endl;
    std::cout << "  消息分发: 请求回调和推送处理" << std::endl;
    std::cout << "\n按Ctrl+C退出测试..." << std::endl;
    
    // 运行15秒后自动退出（用于自动化测试）
    std::this_thread::sleep_for(std::chrono::seconds(15));
    
    std::cout << "\nnano协议客户端测试完成!" << std::endl;
    std::cout << "自动退出测试程序" << std::endl;
    client.stop();
    client.disconnect();
    
    return 0;
}
