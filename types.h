#pragma once

#include <string>
#include <cstdint>
#include <chrono>
#include <functional>
#include <vector>

#include "nlohmann/json.hpp"
using json = nlohmann::json;

using namespace std::chrono_literals;

// Nano协议常量
namespace protocol {
    // Package类型
    enum class PackageType : uint8_t {
        HANDSHAKE = 0x01,
        HANDSHAKE_ACK = 0x02,
        HEARTBEAT = 0x03,
        DATA = 0x04,
        KICK = 0x05
    };
    
    // Message类型
    enum class MessageType : uint8_t {
        REQUEST = 0x00,
        NOTIFY = 0x01,
        RESPONSE = 0x02,
        PUSH = 0x03
    };
    
    constexpr size_t PKG_HEAD_BYTES = 4;
    constexpr size_t MSG_FLAG_BYTES = 1;
    constexpr uint8_t MSG_COMPRESS_ROUTE_MASK = 0x01;
    constexpr uint8_t MSG_TYPE_MASK = 0x07;
}

// nano协议通用数据结构
// 这些是底层协议库提供的基础类型，使用方可以定义自己的业务数据结构
struct BasicRequest {
    std::string data;
    
    NLOHMANN_DEFINE_TYPE_INTRUSIVE(BasicRequest, data)
};

struct BasicResponse {
    int code{0};
    std::string message;
    
    NLOHMANN_DEFINE_TYPE_INTRUSIVE(BasicResponse, code, message)
};

// 回调函数类型
template<typename T>
using ResponseCallback = std::function<void(const T&)>;

using ErrorCallback = std::function<void(const std::string&)>;
using ConnectCallback = std::function<void()>;
using DisconnectCallback = std::function<void()>;

