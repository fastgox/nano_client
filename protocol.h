#pragma once

#include "types.h"
#include <vector>
#include <span>
#include <variant>
#include <string>

namespace protocol {

// C++20 兼容的 expected 替代类型
template<typename T, typename E>
class Expected {
    std::variant<T, E> value_;
    
public:
    Expected(const T& val) : value_(val) {}
    Expected(const E& err) : value_(err) {}
    
    bool has_value() const { return std::holds_alternative<T>(value_); }
    operator bool() const { return has_value(); }
    
    const T& value() const { return std::get<T>(value_); }
    T& value() { return std::get<T>(value_); }
    
    const E& error() const { return std::get<E>(value_); }
    E& error() { return std::get<E>(value_); }
    
    const T& operator*() const { return value(); }
    T& operator*() { return value(); }
};

using EncodeResult = Expected<std::vector<uint8_t>, std::string>;
using DecodeResult = Expected<json, std::string>;

class ProtocolHandler {
public:
    // 编码Package层
    static EncodeResult encodePackage(PackageType type, const std::vector<uint8_t>& body);
    
    // 解码Package层
    static Expected<std::pair<PackageType, std::vector<uint8_t>>, std::string> 
        decodePackage(const std::vector<uint8_t>& data);
    
    // 编码Message层
    static EncodeResult encodeMessage(MessageType type, 
                                     const std::string& route, 
                                     const json& data,
                                     uint32_t requestId = 0);
    
    // 解码Message层
    static DecodeResult decodeMessage(const std::vector<uint8_t>& data);
    
    // 编码请求消息
    static EncodeResult encodeRequest(const std::string& route, 
                                     const json& data, 
                                     uint32_t requestId);
    
    // 编码通知消息
    static EncodeResult encodeNotify(const std::string& route, const json& data);
    
    // 编码握手包
    static EncodeResult encodeHandshake();
    
    // 编码握手确认包
    static EncodeResult encodeHandshakeAck();
    
    // 编码心跳包
    static EncodeResult encodeHeartbeat();
    
    // 解码完整的包（Package + Message）
    static Expected<json, std::string> decodeFullPackage(const std::vector<uint8_t>& data);
    
private:
    // 变长整数编码
    static std::vector<uint8_t> encodeVarint(uint32_t value);
    
    // 变长整数解码
    static Expected<std::pair<uint32_t, size_t>, std::string> 
        decodeVarint(const std::vector<uint8_t>& data);
    
    // 路由编码
    static std::vector<uint8_t> encodeRoute(const std::string& route);
    
    // 路由解码
    static Expected<std::pair<std::string, size_t>, std::string> 
        decodeRoute(const std::vector<uint8_t>& data, bool compressed);
    
    // 握手数据编码
    static std::vector<uint8_t> encodeHandshakeData();
    
    // 检查是否为心跳包
    static bool isHeartbeatPackage(const std::vector<uint8_t>& data);
};

} // namespace protocol
