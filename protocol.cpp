#include "protocol.h"
#include <iostream>

namespace protocol {

// Helper function to create error result
template<typename T, typename E>
Expected<T, E> makeError(const E& error) {
    return Expected<T, E>(error);
}

template<typename T, typename E>
Expected<T, E> makeSuccess(const T& value) {
    return Expected<T, E>(value);
}

// 编码Package层
EncodeResult ProtocolHandler::encodePackage(PackageType type, const std::vector<uint8_t>& body) {
    std::vector<uint8_t> package;
    package.reserve(PKG_HEAD_BYTES + body.size());
    
    // Type (1 byte)
    package.push_back(static_cast<uint8_t>(type));
    
    // Length (3 bytes, big-endian)
    const uint32_t length = static_cast<uint32_t>(body.size());
    if (length > 0xFFFFFF) {
        return makeError<std::vector<uint8_t>, std::string>("Package body too large");
    }
    
    package.push_back((length >> 16) & 0xFF);
    package.push_back((length >> 8) & 0xFF);
    package.push_back(length & 0xFF);
    
    // Body
    package.insert(package.end(), body.begin(), body.end());
    
    return makeSuccess<std::vector<uint8_t>, std::string>(package);
}

// 解码Package层
Expected<std::pair<PackageType, std::vector<uint8_t>>, std::string> 
ProtocolHandler::decodePackage(const std::vector<uint8_t>& data) {
    if (data.size() < PKG_HEAD_BYTES) {
        return makeError<std::pair<PackageType, std::vector<uint8_t>>, std::string>("Package too small");
    }
    
    // 解析Type
    PackageType type = static_cast<PackageType>(data[0]);
    
    // 解析Length (3 bytes, big-endian)
    uint32_t length = (static_cast<uint32_t>(data[1]) << 16) |
                      (static_cast<uint32_t>(data[2]) << 8) |
                      static_cast<uint32_t>(data[3]);
    
    if (data.size() < PKG_HEAD_BYTES + length) {
        return makeError<std::pair<PackageType, std::vector<uint8_t>>, std::string>("Incomplete package");
    }
    
    // 提取Body
    std::vector<uint8_t> body(data.begin() + PKG_HEAD_BYTES, 
                              data.begin() + PKG_HEAD_BYTES + length);
    
    return makeSuccess<std::pair<PackageType, std::vector<uint8_t>>, std::string>(
        std::make_pair(type, body));
}

// 编码Message层 - 符合nano协议标准
EncodeResult ProtocolHandler::encodeMessage(MessageType type, 
                                           const std::string& route, 
                                           const json& data,
                                           uint32_t requestId) {
    std::vector<uint8_t> message;
    
    // 消息标志位 (1 byte)
    // bit 0: 路由压缩标志 (0=不压缩, 1=压缩)
    // bit 1-3: 消息类型
    // bit 4-7: 保留
    uint8_t flag = (static_cast<uint8_t>(type) & MSG_TYPE_MASK) << 1;
    message.push_back(flag);
    
    // 编码请求ID (仅对REQUEST和RESPONSE类型)
    if (type == MessageType::REQUEST || type == MessageType::RESPONSE) {
        auto requestIdBytes = encodeVarint(requestId);
        message.insert(message.end(), requestIdBytes.begin(), requestIdBytes.end());
    }
    
    // 编码路由
    if (!route.empty()) {
        // 路由长度 (1 byte)
        if (route.length() > 255) {
            return makeError<std::vector<uint8_t>, std::string>("Route too long");
        }
        message.push_back(static_cast<uint8_t>(route.length()));
        
        // 路由内容
        message.insert(message.end(), route.begin(), route.end());
    }
    
    // 编码消息体 (JSON)
    const std::string jsonStr = data.dump();
    message.insert(message.end(), jsonStr.begin(), jsonStr.end());
    
    return makeSuccess<std::vector<uint8_t>, std::string>(message);
}

// 解码Message层 - 符合nano协议标准
DecodeResult ProtocolHandler::decodeMessage(const std::vector<uint8_t>& data) {
    if (data.empty()) {
        return makeError<json, std::string>("Empty message data");
    }
    
    size_t offset = 0;
    
    // 解析消息标志位
    if (offset >= data.size()) {
        return makeError<json, std::string>("Incomplete message: missing flag");
    }
    
    uint8_t flag = data[offset++];
    [[maybe_unused]] bool routeCompressed = (flag & MSG_COMPRESS_ROUTE_MASK) != 0;
    MessageType messageType = static_cast<MessageType>((flag >> 1) & MSG_TYPE_MASK);
    
    json result;
    result["messageType"] = static_cast<int>(messageType);
    
    // 解析请求ID (仅对REQUEST和RESPONSE类型)
    if (messageType == MessageType::REQUEST || messageType == MessageType::RESPONSE) {
        std::vector<uint8_t> remainingData(data.begin() + offset, data.end());
        auto requestIdResult = decodeVarint(remainingData);
        if (!requestIdResult) {
            return makeError<json, std::string>("Failed to decode request ID: " + requestIdResult.error());
        }
        
        result["requestId"] = requestIdResult.value().first;
        offset += requestIdResult.value().second;
    }
    
    // 解析路由 (仅对REQUEST和NOTIFY类型)
    if (messageType == MessageType::REQUEST || messageType == MessageType::NOTIFY) {
        if (offset >= data.size()) {
            return makeError<json, std::string>("Incomplete message: missing route length");
        }
        
        uint8_t routeLength = data[offset++];
        if (offset + routeLength > data.size()) {
            return makeError<json, std::string>("Incomplete message: missing route data");
        }
        
        std::string route(data.begin() + offset, data.begin() + offset + routeLength);
        result["route"] = route;
        offset += routeLength;
    }
    
    // 解析消息体 (剩余数据作为JSON)
    if (offset < data.size()) {
        try {
            std::string jsonStr(data.begin() + offset, data.end());
            if (!jsonStr.empty()) {
                json bodyData = json::parse(jsonStr);
                result["data"] = bodyData;
            }
        } catch (const json::exception& e) {
            return makeError<json, std::string>("Failed to parse message body JSON: " + std::string(e.what()));
        }
    }
    
    return makeSuccess<json, std::string>(result);
}

// 编码变长整数 (简化实现)
std::vector<uint8_t> ProtocolHandler::encodeVarint(uint32_t value) {
    std::vector<uint8_t> result;
    
    while (value >= 0x80) {
        result.push_back(static_cast<uint8_t>((value & 0x7F) | 0x80));
        value >>= 7;
    }
    result.push_back(static_cast<uint8_t>(value & 0x7F));
    
    return result;
}

// 解码变长整数 (简化实现)
Expected<std::pair<uint32_t, size_t>, std::string>
ProtocolHandler::decodeVarint(const std::vector<uint8_t>& data) {
    if (data.empty()) {
        return makeError<std::pair<uint32_t, size_t>, std::string>("Empty varint data");
    }
    
    uint32_t result = 0;
    size_t bytesRead = 0;
    
    for (size_t i = 0; i < data.size() && i < 5; ++i) {
        uint8_t byte = data[i];
        result |= static_cast<uint32_t>(byte & 0x7F) << (7 * i);
        bytesRead++;
        
        if ((byte & 0x80) == 0) {
            return makeSuccess<std::pair<uint32_t, size_t>, std::string>(
                std::make_pair(result, bytesRead));
        }
    }
    
    return makeError<std::pair<uint32_t, size_t>, std::string>("Invalid varint");
}

// 编码路由 (简化实现)
std::vector<uint8_t> ProtocolHandler::encodeRoute(const std::string& route) {
    std::vector<uint8_t> result;
    result.insert(result.end(), route.begin(), route.end());
    return result;
}

// 解码路由 (简化实现)
Expected<std::pair<std::string, size_t>, std::string>
ProtocolHandler::decodeRoute(const std::vector<uint8_t>& data, [[maybe_unused]] bool compressed) {
    if (data.empty()) {
        return makeError<std::pair<std::string, size_t>, std::string>("Empty route data");
    }
    
    std::string route(data.begin(), data.end());
    return makeSuccess<std::pair<std::string, size_t>, std::string>(
        std::make_pair(route, data.size()));
}

// 编码请求消息 - 符合nano协议标准
EncodeResult ProtocolHandler::encodeRequest(const std::string& route, 
                                           const json& data, 
                                           uint32_t requestId) {
    // 使用标准消息编码
    auto messageResult = encodeMessage(MessageType::REQUEST, route, data, requestId);
    if (!messageResult) {
        return messageResult;
    }
    
    // 封装为DATA包
    return encodePackage(PackageType::DATA, messageResult.value());
}

// 编码通知消息 - 符合nano协议标准
EncodeResult ProtocolHandler::encodeNotify(const std::string& route, const json& data) {
    // 使用标准消息编码
    auto messageResult = encodeMessage(MessageType::NOTIFY, route, data, 0);
    if (!messageResult) {
        return messageResult;
    }
    
    // 封装为DATA包
    return encodePackage(PackageType::DATA, messageResult.value());
}

// 编码握手包 - nano协议标准
EncodeResult ProtocolHandler::encodeHandshake() {
    // 握手数据
    auto handshakeData = encodeHandshakeData();
    return encodePackage(PackageType::HANDSHAKE, handshakeData);
}

// 编码握手确认包
EncodeResult ProtocolHandler::encodeHandshakeAck() {
    std::vector<uint8_t> empty;
    return encodePackage(PackageType::HANDSHAKE_ACK, empty);
}

// 编码心跳包
EncodeResult ProtocolHandler::encodeHeartbeat() {
    std::vector<uint8_t> empty;
    return encodePackage(PackageType::HEARTBEAT, empty);
}

// 解码完整的包（Package + Message）
Expected<json, std::string> ProtocolHandler::decodeFullPackage(const std::vector<uint8_t>& data) {
    // 首先解码Package层
    auto packageResult = decodePackage(data);
    if (!packageResult) {
        return makeError<json, std::string>("Failed to decode package: " + packageResult.error());
    }
    
    PackageType packageType = packageResult.value().first;
    const std::vector<uint8_t>& packageBody = packageResult.value().second;
    
    json result;
    result["packageType"] = static_cast<int>(packageType);
    
    // 根据包类型处理
    switch (packageType) {
        case PackageType::HANDSHAKE:
            result["type"] = "handshake";
            // 握手包可能包含配置信息
            if (!packageBody.empty()) {
                try {
                    std::string jsonStr(packageBody.begin(), packageBody.end());
                    result["data"] = json::parse(jsonStr);
                } catch (const json::exception&) {
                    // 如果不是JSON，就作为原始数据处理
                    std::string rawDataStr(packageBody.begin(), packageBody.end());
                    result["rawData"] = rawDataStr;
                }
            }
            break;
            
        case PackageType::HANDSHAKE_ACK:
            result["type"] = "handshakeAck";
            break;
            
        case PackageType::HEARTBEAT:
            result["type"] = "heartbeat";
            break;
            
        case PackageType::DATA:
            // 进一步解码Message层
            {
                auto messageResult = decodeMessage(packageBody);
                if (!messageResult) {
                    return makeError<json, std::string>("Failed to decode message: " + messageResult.error());
                }
                result = messageResult.value();
                result["packageType"] = static_cast<int>(packageType);
            }
            break;
            
        case PackageType::KICK:
            result["type"] = "kick";
            if (!packageBody.empty()) {
                try {
                    std::string reason(packageBody.begin(), packageBody.end());
                    result["reason"] = reason;
                } catch (...) {
                    result["reason"] = "Unknown";
                }
            }
            break;
            
        default:
            return makeError<json, std::string>("Unknown package type: " + std::to_string(static_cast<int>(packageType)));
    }
    
    return makeSuccess<json, std::string>(result);
}

// 握手数据编码 - nano协议默认实现
std::vector<uint8_t> ProtocolHandler::encodeHandshakeData() {
    // nano协议的握手数据通常包含：
    // - 版本信息
    // - 支持的特性
    json handshakeData;
    handshakeData["version"] = "1.0";
    handshakeData["type"] = "nano-client";
    handshakeData["compression"] = false;
    
    std::string jsonStr = handshakeData.dump();
    return std::vector<uint8_t>(jsonStr.begin(), jsonStr.end());
}

// 检查是否为心跳包
bool ProtocolHandler::isHeartbeatPackage(const std::vector<uint8_t>& data) {
    if (data.size() < PKG_HEAD_BYTES) {
        return false;
    }
    
    PackageType type = static_cast<PackageType>(data[0]);
    return type == PackageType::HEARTBEAT;
}

} // namespace protocol