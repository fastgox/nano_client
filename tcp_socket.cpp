#include "tcp_socket.h"
#include <iostream>
#include <cstring>
#include <vector>

#ifdef _WIN32
std::atomic<int> TcpSocket::wsaInitCount_{0};
#endif

TcpSocket::TcpSocket() 
    : socket_(INVALID_SOCKET)
    , receiveBuffer_(4096) {
    initializeWinsock();
}

TcpSocket::~TcpSocket() {
    stopReceiving();
    disconnect();
    cleanupWinsock();
}

TcpSocket::TcpSocket(TcpSocket&& other) noexcept
    : socket_(other.socket_)
    , connected_(other.connected_.load())
    , receiving_(other.receiving_.load())
    , receiveThread_(std::move(other.receiveThread_))
    , onConnect_(std::move(other.onConnect_))
    , onDisconnect_(std::move(other.onDisconnect_))
    , onError_(std::move(other.onError_))
    , onData_(std::move(other.onData_))
    , receiveBuffer_(std::move(other.receiveBuffer_)) {
    
    other.socket_ = INVALID_SOCKET;
    other.connected_ = false;
    other.receiving_ = false;
}

TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept {
    if (this != &other) {
        stopReceiving();
        disconnect();
        
        socket_ = other.socket_;
        connected_ = other.connected_.load();
        receiving_ = other.receiving_.load();
        receiveThread_ = std::move(other.receiveThread_);
        onConnect_ = std::move(other.onConnect_);
        onDisconnect_ = std::move(other.onDisconnect_);
        onError_ = std::move(other.onError_);
        onData_ = std::move(other.onData_);
        receiveBuffer_ = std::move(other.receiveBuffer_);
        
        other.socket_ = INVALID_SOCKET;
        other.connected_ = false;
        other.receiving_ = false;
    }
    return *this;
}

void TcpSocket::initializeWinsock() {
#ifdef _WIN32
    if (wsaInitCount_.fetch_add(1) == 0) {
        WSADATA wsaData;
        int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
        if (result != 0) {
            std::cerr << "WSAStartup failed: " << result << std::endl;
        }
    }
#endif
}

void TcpSocket::cleanupWinsock() {
#ifdef _WIN32
    if (wsaInitCount_.fetch_sub(1) == 1) {
        WSACleanup();
    }
#endif
}

bool TcpSocket::connect(const std::string& host, uint16_t port) {
    if (connected_) {
        return true;
    }
    
    std::cout << "连接服务器: " << host << ":" << port << std::endl;
    
    // 创建socket
    socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_ == INVALID_SOCKET) {
        if (onError_) {
            onError_("创建socket失败: " + getLastError());
        }
        return false;
    }
    
    // 解析主机地址
    struct addrinfo hints = {};
    struct addrinfo* result = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    
    int ret = getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &result);
    if (ret != 0) {
        CLOSE_SOCKET(socket_);
        socket_ = INVALID_SOCKET;
        if (onError_) {
            onError_("域名解析失败: " + host);
        }
        return false;
    }
    
    // 连接服务器
    ret = ::connect(socket_, result->ai_addr, static_cast<int>(result->ai_addrlen));
    freeaddrinfo(result);
    
    if (ret == SOCKET_ERROR) {
        CLOSE_SOCKET(socket_);
        socket_ = INVALID_SOCKET;
        if (onError_) {
            onError_("连接失败: " + getLastError());
        }
        return false;
    }
    
    // 设置默认选项
    setNoDelay(true);
    setKeepAlive(true);
    
    connected_ = true;
    std::cout << "✅ 连接成功!" << std::endl;
    
    // 触发连接回调
    if (onConnect_) {
        onConnect_();
    }
    
    return true;
}

void TcpSocket::disconnect() {
    if (!connected_) return;
    
        std::cout << "🔌 断开连接..." << std::endl;
    
    connected_ = false;
    
    if (socket_ != INVALID_SOCKET) {
        CLOSE_SOCKET(socket_);
        socket_ = INVALID_SOCKET;
    }
    
    // 触发断开连接回调
    if (onDisconnect_) {
        onDisconnect_();
    }
    
        std::cout << "✅ 已断开连接" << std::endl;
}

bool TcpSocket::isConnected() const noexcept {
    return connected_;
}

bool TcpSocket::send(const std::vector<uint8_t>& data) {
    return send(data.data(), data.size());
}

bool TcpSocket::send(const void* data, size_t size) {
    if (!connected_ || socket_ == INVALID_SOCKET) {
        if (onError_) {
            onError_("未连接到服务器");
        }
        return false;
    }
    
    const char* ptr = static_cast<const char*>(data);
    size_t totalSent = 0;
    
    while (totalSent < size) {
        int sent = ::send(socket_, ptr + totalSent, 
                         static_cast<int>(size - totalSent), 0);
        
        if (sent == SOCKET_ERROR) {
            std::string error = getLastError();
            std::cerr << "发送数据失败: " << error << std::endl;
            
            if (onError_) {
                onError_("发送数据失败: " + error);
            }
            
            connected_ = false;
            return false;
        }
        
        totalSent += sent;
    }
    
    std::cout << "📤 发送数据: " << size << " 字节" << std::endl;
    return true;
}

void TcpSocket::setNoDelay(bool enable) {
    if (socket_ == INVALID_SOCKET) return;
    
    int flag = enable ? 1 : 0;
    setsockopt(socket_, IPPROTO_TCP, TCP_NODELAY, 
               reinterpret_cast<const char*>(&flag), sizeof(flag));
}

void TcpSocket::setKeepAlive(bool enable) {
    if (socket_ == INVALID_SOCKET) return;
    
    int flag = enable ? 1 : 0;
    setsockopt(socket_, SOL_SOCKET, SO_KEEPALIVE, 
               reinterpret_cast<const char*>(&flag), sizeof(flag));
}

void TcpSocket::setReceiveTimeout(std::chrono::milliseconds timeout) {
    if (socket_ == INVALID_SOCKET) return;
    
#ifdef _WIN32
    DWORD timeoutMs = static_cast<DWORD>(timeout.count());
    setsockopt(socket_, SOL_SOCKET, SO_RCVTIMEO, 
               reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
#else
    struct timeval tv;
    tv.tv_sec = timeout.count() / 1000;
    tv.tv_usec = (timeout.count() % 1000) * 1000;
    setsockopt(socket_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
#endif
}

void TcpSocket::setSendTimeout(std::chrono::milliseconds timeout) {
    if (socket_ == INVALID_SOCKET) return;
    
#ifdef _WIN32
    DWORD timeoutMs = static_cast<DWORD>(timeout.count());
    setsockopt(socket_, SOL_SOCKET, SO_SNDTIMEO, 
               reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
#else
    struct timeval tv;
    tv.tv_sec = timeout.count() / 1000;
    tv.tv_usec = (timeout.count() % 1000) * 1000;
    setsockopt(socket_, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
}

void TcpSocket::setConnectCallback(ConnectCallback callback) {
    onConnect_ = std::move(callback);
}

void TcpSocket::setDisconnectCallback(DisconnectCallback callback) {
    onDisconnect_ = std::move(callback);
}

void TcpSocket::setErrorCallback(ErrorCallback callback) {
    onError_ = std::move(callback);
}

void TcpSocket::setDataCallback(DataCallback callback) {
    onData_ = std::move(callback);
}

void TcpSocket::startReceiving() {
    if (receiving_ || !connected_) {
        return;
    }
    
    receiving_ = true;
    receiveThread_ = std::thread([this]() {
        receiveLoop();
    });
}

void TcpSocket::stopReceiving() {
    if (!receiving_) return;
    
    std::cout << "🛑 停止接收线程..." << std::endl;
    receiving_ = false;
    
    if (receiveThread_.joinable()) {
        receiveThread_.join();
    }
    
    std::cout << "✅ 接收线程已停止" << std::endl;
}

int TcpSocket::receive(void* buffer, size_t size) {
    if (!connected_ || socket_ == INVALID_SOCKET) {
        return -1;
    }
    
    int received = recv(socket_, static_cast<char*>(buffer), 
                       static_cast<int>(size), 0);
    
    if (received == SOCKET_ERROR) {
        std::string error = getLastError();
        if (onError_) {
            onError_("接收数据失败: " + error);
        }
        connected_ = false;
        return -1;
    }
    
    if (received == 0) {
        // 连接已关闭
            std::cout << "🔌 服务器关闭了连接" << std::endl;
        connected_ = false;
        if (onDisconnect_) {
            onDisconnect_();
        }
        return 0;
    }
    
    return received;
}

std::vector<uint8_t> TcpSocket::receive(size_t maxSize) {
    std::vector<uint8_t> buffer(maxSize);
    int received = receive(buffer.data(), maxSize);
    
    if (received > 0) {
        buffer.resize(received);
        return buffer;
    }
    
    return {};
}

void TcpSocket::receiveLoop() {
    std::cout << "🔄 接收线程启动" << std::endl;
    
    while (receiving_ && connected_) {
        if (waitForData(std::chrono::milliseconds(100))) {
            int received = receive(receiveBuffer_.data(), receiveBuffer_.size());
            
            if (received > 0) {
                std::cout << "📥 接收数据: " << received << " 字节" << std::endl;
                
                if (onData_) {
                    std::vector<uint8_t> data(receiveBuffer_.begin(), 
                                            receiveBuffer_.begin() + received);
                    onData_(data);
                }
            } else if (received == 0) {
                // 连接关闭
                break;
            }
        }
    }
    
    std::cout << "🔄 接收线程退出" << std::endl;
}

bool TcpSocket::setNonBlocking(bool enable) {
    if (socket_ == INVALID_SOCKET) return false;
    
#ifdef _WIN32
    u_long mode = enable ? 1 : 0;
    return ioctlsocket(socket_, FIONBIO, &mode) == 0;
#else
    int flags = fcntl(socket_, F_GETFL, 0);
    if (flags == -1) return false;
    
    if (enable) {
        flags |= O_NONBLOCK;
    } else {
        flags &= ~O_NONBLOCK;
    }
    
    return fcntl(socket_, F_SETFL, flags) == 0;
#endif
}

bool TcpSocket::waitForData(std::chrono::milliseconds timeout) {
    if (socket_ == INVALID_SOCKET) return false;
    
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(socket_, &readfds);
    
    struct timeval tv;
    tv.tv_sec = timeout.count() / 1000;
    tv.tv_usec = (timeout.count() % 1000) * 1000;
    
    int result = select(static_cast<int>(socket_ + 1), &readfds, nullptr, nullptr, &tv);
    return result > 0 && FD_ISSET(socket_, &readfds);
}

std::string TcpSocket::getLastError() const {
#ifdef _WIN32
    int errorCode = WSAGetLastError();
    wchar_t* msg = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM,
                   nullptr, errorCode, 0, (wchar_t*)&msg, 0, nullptr);
    
    std::string result;
    if (msg) {
        // 将宽字符转换为UTF-8
        int utf8_len = WideCharToMultiByte(CP_UTF8, 0, msg, -1, nullptr, 0, nullptr, nullptr);
        if (utf8_len > 0) {
            std::vector<char> utf8_str(utf8_len);
            WideCharToMultiByte(CP_UTF8, 0, msg, -1, utf8_str.data(), utf8_len, nullptr, nullptr);
            result = utf8_str.data();
        } else {
            result = "Unknown error";
        }
        LocalFree(msg);
    } else {
        result = "Unknown error";
    }
    return result;
#else
    return std::string(strerror(errno));
#endif
}


