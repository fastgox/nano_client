#include "nano_client.h"
#include <iostream>
#include <chrono>

NanoClient::NanoClient() {
    std::cout << "🎮 FastGox Nano客户端初始化开始..." << std::endl;
    initializeModules();
    std::cout << "🎮 FastGox Nano客户端初始化完成" << std::endl;
}

NanoClient::~NanoClient() {
    stop();
    disconnect();
    std::cout << "🎮 FastGox Nano客户端已销毁" << std::endl;
}

void NanoClient::initializeModules() {
    // 初始化nano协议底层模块
    connection_ = std::make_unique<TcpConnection>();
    messageHandler_ = std::make_unique<MessageHandler>();
    
    // 设置连接模块的数据回调，用于处理接收到的消息
    connection_->setDataCallback([this](const std::vector<uint8_t>& data) {
        messageHandler_->handleMessage(data);
    });
    
    std::cout << "📦 nano协议底层模块初始化完成" << std::endl;
}

// ============ 连接管理 ============
bool NanoClient::connect(const std::string& host, uint16_t port) {
    return connection_->connect(host, port);
}

void NanoClient::disconnect() {
    connection_->disconnect();
}

bool NanoClient::isConnected() const noexcept {
    return connection_->isConnected();
}

// ============ 事件回调设置 ============
void NanoClient::setConnectCallback(ConnectCallback callback) {
    connection_->setConnectCallback(std::move(callback));
}

void NanoClient::setDisconnectCallback(DisconnectCallback callback) {
    connection_->setDisconnectCallback(std::move(callback));
}

void NanoClient::setErrorCallback(ErrorCallback callback) {
    connection_->setErrorCallback(callback);
    messageHandler_->setErrorCallback(std::move(callback));
}

// ============ nano协议底层交互 ============

// ============ 推送消息处理 ============
void NanoClient::registerPushHandler(const std::string& route, std::function<void(const json&)> callback) {
    messageHandler_->registerPushHandler(route, std::move(callback));
}

void NanoClient::removePushHandler(const std::string& route) {
    messageHandler_->removePushHandler(route);
}

// ============ 客户端生命周期 ============
void NanoClient::run() {
    if (!isConnected()) {
        std::cerr << "❌ 客户端未连接，无法启动" << std::endl;
        return;
    }
    
    connection_->startNetworkThread();
    std::cout << "🚀 客户端已启动" << std::endl;
}

void NanoClient::stop() {
    connection_->stopNetworkThread();
    std::cout << "🛑 客户端已停止" << std::endl;
}

// ============ 内部方法 ============
bool NanoClient::sendData(const std::vector<uint8_t>& data) {
    return connection_->sendData(data);
}
