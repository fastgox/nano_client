#pragma once

#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <thread>
#include <chrono>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    using socket_t = SOCKET;
    #define SOCKET_ERROR_CODE WSAGetLastError()
    #define CLOSE_SOCKET closesocket
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <netinet/tcp.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <netdb.h>
    #include <fcntl.h>
    #include <errno.h>
    using socket_t = int;
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define SOCKET_ERROR_CODE errno
    #define CLOSE_SOCKET close
#endif

/**
 * @brief TCP Socket封装类
 * 跨平台TCP连接实现
 */
class TcpSocket {
public:
    using ConnectCallback = std::function<void()>;
    using DisconnectCallback = std::function<void()>;
    using ErrorCallback = std::function<void(const std::string&)>;
    using DataCallback = std::function<void(const std::vector<uint8_t>&)>;

    TcpSocket();
    ~TcpSocket();
    
    // 禁用拷贝，允许移动
    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;
    TcpSocket(TcpSocket&& other) noexcept;
    TcpSocket& operator=(TcpSocket&& other) noexcept;
    
    // 连接管理
    bool connect(const std::string& host, uint16_t port);
    void disconnect();
    bool isConnected() const noexcept;
    
    // 数据传输
    bool send(const std::vector<uint8_t>& data);
    bool send(const void* data, size_t size);
    
    // 设置socket选项
    void setNoDelay(bool enable = true);
    void setKeepAlive(bool enable = true);
    void setReceiveTimeout(std::chrono::milliseconds timeout);
    void setSendTimeout(std::chrono::milliseconds timeout);
    
    // 事件回调
    void setConnectCallback(ConnectCallback callback);
    void setDisconnectCallback(DisconnectCallback callback);
    void setErrorCallback(ErrorCallback callback);
    void setDataCallback(DataCallback callback);
    
    // 异步接收
    void startReceiving();
    void stopReceiving();
    
    // 同步接收
    int receive(void* buffer, size_t size);
    std::vector<uint8_t> receive(size_t maxSize = 4096);
    
    // 获取错误信息
    std::string getLastError() const;
    
private:
    void initializeWinsock();
    void cleanupWinsock();
    void receiveLoop();
    bool setNonBlocking(bool enable);
    bool waitForData(std::chrono::milliseconds timeout);
    
private:
    socket_t socket_;
    std::atomic<bool> connected_{false};
    std::atomic<bool> receiving_{false};
    std::thread receiveThread_;
    
    // 回调函数
    ConnectCallback onConnect_;
    DisconnectCallback onDisconnect_;
    ErrorCallback onError_;
    DataCallback onData_;
    
    // 接收缓冲区
    std::vector<uint8_t> receiveBuffer_;
    
#ifdef _WIN32
    static std::atomic<int> wsaInitCount_;
#endif
};
