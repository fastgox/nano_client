#pragma once

#include "types.h"
#include <unordered_map>
#include <mutex>
#include <functional>
#include <atomic>
#include <span>
#include "protocol.h"

/**
 * @brief 消息处理器类
 * 负责处理协议层的消息编解码、请求响应匹配和推送消息分发
 */
class MessageHandler {
public:
    using RequestCallback = std::function<void(const json&)>;
    using PushCallback = std::function<void(const json&)>;
    
    explicit MessageHandler();
    ~MessageHandler();
    
    // 禁用拷贝，允许移动
    MessageHandler(const MessageHandler&) = delete;
    MessageHandler& operator=(const MessageHandler&) = delete;
    MessageHandler(MessageHandler&&) = delete;
    MessageHandler& operator=(MessageHandler&&) = delete;
    
    // 消息处理
    void handleMessage(const std::vector<uint8_t>& data);
    
    // 请求管理
    uint32_t generateRequestId();
    void registerRequest(uint32_t requestId, RequestCallback callback);
    void removeRequest(uint32_t requestId);
    
    // 推送消息处理
    void registerPushHandler(const std::string& route, PushCallback callback);
    void removePushHandler(const std::string& route);
    
    // 消息编码
    template<typename RequestType, typename ResponseType>
    std::vector<uint8_t> encodeRequest(const std::string& route, 
                                      const RequestType& req, 
                                      uint32_t requestId);
    
    template<typename RequestType>
    std::vector<uint8_t> encodeNotify(const std::string& route, 
                                     const RequestType& req);
    
    // 设置错误回调
    void setErrorCallback(ErrorCallback callback);
    
    // 序列化辅助函数（适配简化版nlohmann/json）
    template<typename T>
    void serializeToJson(json& j, const T& obj);
    
private:
    // 内部消息处理
    void handleResponse(uint32_t requestId, const json& data);
    void handlePush(const std::string& route, const json& data);
    void handleDataMessage(const json& message);
    
private:
    // 请求管理
    std::atomic<uint32_t> nextRequestId_{1};
    std::unordered_map<uint32_t, RequestCallback> pendingRequests_;
    std::mutex requestMutex_;
    
    // 推送消息处理
    std::unordered_map<std::string, PushCallback> pushHandlers_;
    std::mutex pushMutex_;
    
    // 错误回调
    ErrorCallback onError_;
};

// 模板方法实现
template<typename RequestType, typename ResponseType>
std::vector<uint8_t> MessageHandler::encodeRequest(const std::string& route, 
                                                  const RequestType& req, 
                                                  uint32_t requestId) {
    // 手动创建JSON对象（适配简化版nlohmann/json）
    json reqJson;
    serializeToJson(reqJson, req);
    
    // 编码消息
    auto encoded = protocol::ProtocolHandler::encodeRequest(route, reqJson, requestId);
    if (!encoded) {
        if (onError_) {
            onError_("编码请求失败: " + encoded.error());
        }
        return {};
    }
    
    return encoded.value();
}

template<typename RequestType>
std::vector<uint8_t> MessageHandler::encodeNotify(const std::string& route, 
                                                  const RequestType& req) {
    // 手动创建JSON对象（适配简化版nlohmann/json）
    json reqJson;
    serializeToJson(reqJson, req);
    
    // 编码通知消息
    auto encoded = protocol::ProtocolHandler::encodeNotify(route, reqJson);
    if (!encoded) {
        if (onError_) {
            onError_("编码通知失败: " + encoded.error());
        }
        return {};
    }
    
    return encoded.value();
}

// 基础序列化函数特化实现
template<>
inline void MessageHandler::serializeToJson(json& j, const BasicRequest& obj) {
    j["data"] = obj.data;
}

template<>
inline void MessageHandler::serializeToJson(json& j, const BasicResponse& obj) {
    j["code"] = obj.code;
    j["message"] = obj.message;
}

// nlohmann::json 类型的序列化（直接使用输入的json对象）
template<>
inline void MessageHandler::serializeToJson(json& j, const json& obj) {
    j = obj;  // 直接赋值
}