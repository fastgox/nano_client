#pragma once

#include "types.h"
#include "tcp_socket.h"
#include <memory>
#include <atomic>
#include <vector>
#include <functional>

/**
 * @brief TCP网络连接管理类
 * 处理TCP连接和消息协议
 */
class TcpConnection {
public:
    using DataCallback = std::function<void(const std::vector<uint8_t>&)>;
    
    explicit TcpConnection();
    ~TcpConnection();
    
    // 禁用拷贝，允许移动
    TcpConnection(const TcpConnection&) = delete;
    TcpConnection& operator=(const TcpConnection&) = delete;
    TcpConnection(TcpConnection&&) = delete;
    TcpConnection& operator=(TcpConnection&&) = delete;
    
    // 连接管理
    [[nodiscard]] bool connect(const std::string& host, uint16_t port);
    void disconnect();
    [[nodiscard]] bool isConnected() const noexcept;
    
    // 数据传输
    bool sendData(const std::vector<uint8_t>& data);
    
    // 事件回调设置
    void setConnectCallback(ConnectCallback callback);
    void setDisconnectCallback(DisconnectCallback callback);
    void setErrorCallback(ErrorCallback callback);
    void setDataCallback(DataCallback callback);
    
    // 启动/停止网络线程
    void startNetworkThread();
    void stopNetworkThread();
    
    // nano协议握手
    bool performHandshake();
    void sendHeartbeat();
    
    // 握手状态查询
    bool isHandshakeCompleted() const noexcept;
    
private:
    // 消息处理
    void processMessageBuffer();
    void onDataReceived(const std::vector<uint8_t>& data);
    void handleHandshakeResponse(const std::vector<uint8_t>& data);
    
private:
    // TCP Socket
    std::unique_ptr<TcpSocket> socket_;
    std::string host_;
    uint16_t port_;
    std::atomic<bool> connected_{false};
    std::atomic<bool> running_{false};
    
    // nano协议握手状态
    std::atomic<bool> handshakeCompleted_{false};
    
    // 消息缓冲区
    std::vector<uint8_t> messageBuffer_;
    
    // 回调函数
    ConnectCallback onConnect_;
    DisconnectCallback onDisconnect_;
    ErrorCallback onError_;
    DataCallback onData_;
};
