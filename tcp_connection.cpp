#include "tcp_connection.h"
#include "protocol.h"
#include <iostream>
#include <chrono>
#include <string>
#include <thread>

TcpConnection::TcpConnection() 
    : socket_(std::make_unique<TcpSocket>()) {
    std::cout << "🔗 TCP连接模块初始化完成" << std::endl;
}

TcpConnection::~TcpConnection() {
    stopNetworkThread();
    disconnect();
    std::cout << "🔗 TCP连接模块已销毁" << std::endl;
}

bool TcpConnection::connect(const std::string& host, uint16_t port) {
    host_ = host;
    port_ = port;
    
    // 设置回调
    socket_->setConnectCallback([this]() {
        connected_ = true;
        if (onConnect_) {
            onConnect_();
        }
    });
    
    socket_->setDisconnectCallback([this]() {
        connected_ = false;
        if (onDisconnect_) {
            onDisconnect_();
        }
    });
    
    socket_->setErrorCallback([this](const std::string& error) {
        if (onError_) {
            onError_(error);
        }
    });
    
    socket_->setDataCallback([this](const std::vector<uint8_t>& data) {
        onDataReceived(data);
    });
    
    // 连接服务器
    bool result = socket_->connect(host, port);
    if (result) {
        connected_ = true;
        
        // 执行nano协议握手
        if (!performHandshake()) {
            std::cerr << "❌ nano协议握手失败" << std::endl;
            disconnect();
            return false;
        }
    }
    
    return result;
}

void TcpConnection::disconnect() {
    if (!connected_) return;
    
    connected_ = false;
    socket_->disconnect();
}

bool TcpConnection::isConnected() const noexcept {
    return connected_;
}

bool TcpConnection::sendData(const std::vector<uint8_t>& data) {
    if (!connected_) {
        if (onError_) {
            onError_("未连接到服务器");
        }
        return false;
    }
    
    return socket_->send(data);
}

void TcpConnection::setConnectCallback(ConnectCallback callback) {
    onConnect_ = std::move(callback);
}

void TcpConnection::setDisconnectCallback(DisconnectCallback callback) {
    onDisconnect_ = std::move(callback);
}

void TcpConnection::setErrorCallback(ErrorCallback callback) {
    onError_ = std::move(callback);
}

void TcpConnection::setDataCallback(DataCallback callback) {
    onData_ = std::move(callback);
}

void TcpConnection::startNetworkThread() {
    if (running_ || !connected_) {
        return;
    }
    
    running_ = true;
    socket_->startReceiving();
}

void TcpConnection::stopNetworkThread() {
    if (!running_) return;
    
    std::cout << "🛑 停止网络线程..." << std::endl;
    running_ = false;
    socket_->stopReceiving();
    std::cout << "✅ 网络线程已停止" << std::endl;
}

void TcpConnection::onDataReceived(const std::vector<uint8_t>& data) {
    std::cout << "📥 接收数据: " << data.size() << " 字节" << std::endl;
    
    // 添加到消息缓冲区
    messageBuffer_.insert(messageBuffer_.end(), data.begin(), data.end());
    
    // 处理完整的消息包
    processMessageBuffer();
}

void TcpConnection::processMessageBuffer() {
    while (messageBuffer_.size() >= 4) { // 至少需要包头
        // 尝试解析包
        auto packageResult = protocol::ProtocolHandler::decodePackage(messageBuffer_);
        
        if (!packageResult) {
            // 解析失败，可能数据不完整
            break;
        }
        
        auto [type, body] = packageResult.value();
        
        // 计算整个包的大小
        size_t packageSize = 4 + body.size();
        
        // 为上层重新组装完整的包数据（包含包头）
        std::vector<uint8_t> fullPackage(messageBuffer_.begin(), 
                                        messageBuffer_.begin() + packageSize);
        
        // 通知上层处理消息
        if (onData_) {
            onData_(fullPackage);
        }
        
        // 从缓冲区移除已处理的数据
        messageBuffer_.erase(messageBuffer_.begin(), 
                           messageBuffer_.begin() + packageSize);
    }
}

// nano协议握手实现
bool TcpConnection::performHandshake() {
    std::cout << "🤝 开始 nano 协议握手..." << std::endl;
    
    // 发送握手包
    auto handshakePacket = protocol::ProtocolHandler::encodeHandshake();
    if (!handshakePacket) {
        std::cerr << "❌ 握手包编码失败: " << handshakePacket.error() << std::endl;
        return false;
    }
    
    if (!socket_->send(handshakePacket.value())) {
        std::cerr << "❌ 发送握手包失败" << std::endl;
        return false;
    }
    
    std::cout << "✅ 握手包已发送，等待服务器响应..." << std::endl;
    
    // 在实际实现中，这里应该等待和处理服务器的握手响应
    // 为了简化，这里假设握手成功
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    return true;
}

void TcpConnection::sendHeartbeat() {
    if (!connected_) {
        return;
    }
    
    auto heartbeatPacket = protocol::ProtocolHandler::encodeHeartbeat();
    if (heartbeatPacket) {
        socket_->send(heartbeatPacket.value());
        std::cout << "💓 心跳包已发送" << std::endl;
    }
}
