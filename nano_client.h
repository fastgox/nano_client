#pragma once

#include "types.h"
#include "tcp_connection.h"
#include "message_handler.h"
// 移除业务模块依赖
#include <memory>
#include <iostream>
#include <chrono>

/**
 * @brief FastGox Nano 客户端主类
 * 整合各个功能模块，提供统一的客户端接口
 */
class NanoClient {
public:
    explicit NanoClient();
    ~NanoClient();
    
    // 禁用拷贝，允许移动
    NanoClient(const NanoClient&) = delete;
    NanoClient& operator=(const NanoClient&) = delete;
    NanoClient(NanoClient&&) = default;
    NanoClient& operator=(NanoClient&&) = default;
    
    // 连接管理
    [[nodiscard]] bool connect(const std::string& host, uint16_t port);
    void disconnect();
    [[nodiscard]] bool isConnected() const noexcept;
    
    // 事件回调设置
    void setConnectCallback(ConnectCallback callback);
    void setDisconnectCallback(DisconnectCallback callback);
    void setErrorCallback(ErrorCallback callback);
    
    // nano协议底层交互接口
    
    // 通用请求方法
    template<typename RequestType, typename ResponseType>
    void request(const std::string& route, 
                const RequestType& req, 
                ResponseCallback<ResponseType> callback);
    
    // 通知方法
    template<typename RequestType>
    void notify(const std::string& route, const RequestType& req);
    
    // 推送消息处理
    void registerPushHandler(const std::string& route, std::function<void(const json&)> callback);
    void removePushHandler(const std::string& route);
    
    // 启动客户端事件循环
    void run();
    void stop();
    
    // 获取底层模块引用
    TcpConnection& getConnection() { return *connection_; }
    MessageHandler& getMessageHandler() { return *messageHandler_; }
    
private:
    // 初始化模块
    void initializeModules();
    
    // 发送数据的统一接口
    bool sendData(const std::vector<uint8_t>& data);
    
private:
    // nano协议底层模块
    std::unique_ptr<TcpConnection> connection_;
    std::unique_ptr<MessageHandler> messageHandler_;
};

// 模板方法实现
template<typename RequestType, typename ResponseType>
void NanoClient::request(const std::string& route, 
                        const RequestType& req, 
                        ResponseCallback<ResponseType> callback) {
    if (!isConnected()) {
        return;
    }
    
    const uint32_t requestId = messageHandler_->generateRequestId();
    
    // 注册回调
    messageHandler_->registerRequest(requestId, [callback](const json& response) {
        try {
            ResponseType resp = response.get<ResponseType>();
            callback(resp);
        } catch (const std::exception& e) {
            std::cerr << "❌ 响应解析失败: " << e.what() << std::endl;
        }
    });
    
    // 编码并发送消息
    auto encoded = messageHandler_->encodeRequest<RequestType, ResponseType>(route, req, requestId);
    if (!encoded.empty()) {
        sendData(encoded);
    } else {
        messageHandler_->removeRequest(requestId);
    }
}

template<typename RequestType>
void NanoClient::notify(const std::string& route, const RequestType& req) {
    if (!isConnected()) {
        return;
    }
    
    // 编码并发送通知消息
    auto encoded = messageHandler_->encodeNotify<RequestType>(route, req);
    if (!encoded.empty()) {
        sendData(encoded);
    }
}

