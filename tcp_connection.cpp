#include "tcp_connection.h"
#include "protocol.h"
#include <iostream>
#include <chrono>
#include <string>
#include <thread>

TcpConnection::TcpConnection() 
    : socket_(std::make_unique<TcpSocket>()) {
    std::cout << "TCP连接模块初始化完成" << std::endl;
}

TcpConnection::~TcpConnection() {
    stopNetworkThread();
    disconnect();
    std::cout << "TCP连接模块已销毁" << std::endl;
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
        handshakeCompleted_ = false;
        
        // 执行nano协议握手
        if (!performHandshake()) {
            std::cerr << "nano协议握手失败" << std::endl;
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
    
    if (!handshakeCompleted_) {
        if (onError_) {
            onError_("nano协议握手未完成，不能发送数据");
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
        
        // 特殊处理握手响应
        if (!handshakeCompleted_) {
            if (type == protocol::PackageType::HANDSHAKE) {
                // 服务器的握手响应也是HANDSHAKE类型(0x01)
                handleHandshakeResponse(fullPackage);
            } else {
                std::cout << "⚠️ 握手未完成，收到意外消息类型: " << static_cast<int>(type) << " (期望HANDSHAKE=" << static_cast<int>(protocol::PackageType::HANDSHAKE) << ")" << std::endl;
            }
        } else {
            // 只有握手完成后才向上层传递消息
            if (onData_) {
                onData_(fullPackage);
            }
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
        std::cerr << "握手包编码失败: " << handshakePacket.error() << std::endl;
        return false;
    }
    
    if (!socket_->send(handshakePacket.value())) {
        std::cerr << "发送握手包失败" << std::endl;
        return false;
    }
    
    std::cout << "✅ 握手包已发送，等待服务器响应..." << std::endl;
    
    // 等待握手完成（最多等待5秒）
    auto startTime = std::chrono::steady_clock::now();
    const auto timeout = std::chrono::seconds(5);
    
    // 启动接收来处理握手响应
    socket_->startReceiving();
    
    while (!handshakeCompleted_) {
        auto currentTime = std::chrono::steady_clock::now();
        if (currentTime - startTime > timeout) {
            std::cerr << "握手超时" << std::endl;
            return false;
        }
        
        if (!connected_) {
            std::cerr << "连接已断开" << std::endl;
            return false;
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    std::cout << "nano协议握手成功!" << std::endl;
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

bool TcpConnection::isHandshakeCompleted() const noexcept {
    return handshakeCompleted_;
}

void TcpConnection::handleHandshakeResponse(const std::vector<uint8_t>& data) {
    std::cout << "📥 收到服务器握手响应，解析中..." << std::endl;
    
    // 解析握手响应包
    auto packageResult = protocol::ProtocolHandler::decodeFullPackage(data);
    if (!packageResult) {
        std::cerr << "握手响应解析失败: " << packageResult.error() << std::endl;
        return;
    }
    
    const auto& response = packageResult.value();
    
    // 检查是否是服务器的握手响应包(类型0x01)
    if (response.contains("packageType") && 
        response["packageType"] == static_cast<int>(protocol::PackageType::HANDSHAKE)) {
        
        std::cout << "✅ 服务器握手响应已接收，发送握手ACK..." << std::endl;
        
        // 发送客户端握手ACK (类型0x02)
        auto handshakeAck = protocol::ProtocolHandler::encodeHandshakeAck();
        if (!handshakeAck) {
            std::cerr << "握手ACK编码失败: " << handshakeAck.error() << std::endl;
            return;
        }
        
        if (!socket_->send(handshakeAck.value())) {
            std::cerr << "发送握手ACK失败" << std::endl;
            return;
        }
        
        std::cout << "📤 握手ACK已发送" << std::endl;
        handshakeCompleted_ = true;
        std::cout << "✅ nano协议握手完成!" << std::endl;
        
    } else {
        std::cerr << "⚠️ 收到意外的握手响应类型: " << response.dump() << std::endl;
    }
}
