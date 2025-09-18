#include "message_handler.h"
#include "protocol.h"
#include <iostream>

MessageHandler::MessageHandler() {
    std::cout << "📨 消息处理器初始化完成" << std::endl;
}

MessageHandler::~MessageHandler() {
    std::cout << "📨 消息处理器已销毁" << std::endl;
}

void MessageHandler::handleMessage(const std::vector<uint8_t>& data) {
    // 简化实现：尝试解析JSON数据
    try {
        std::string jsonStr(data.begin(), data.end());
        json message = json::parse(jsonStr);
        
        // 简单分发逻辑
        if (message.contains("route")) {
            std::string route = message["route"];
            handlePush(route, message);
        } else {
            handlePush("response", message);
        }
    } catch (const json::exception& e) {
        std::cerr << "❌ JSON解析失败: " << e.what() << std::endl;
        if (onError_) {
            onError_("JSON解析失败: " + std::string(e.what()));
        }
    }
}

uint32_t MessageHandler::generateRequestId() {
    return nextRequestId_.fetch_add(1);
}

void MessageHandler::registerRequest(uint32_t requestId, RequestCallback callback) {
    std::lock_guard<std::mutex> lock(requestMutex_);
    pendingRequests_[requestId] = std::move(callback);
}

void MessageHandler::removeRequest(uint32_t requestId) {
    std::lock_guard<std::mutex> lock(requestMutex_);
    pendingRequests_.erase(requestId);
}

void MessageHandler::registerPushHandler(const std::string& route, PushCallback callback) {
    std::lock_guard<std::mutex> lock(pushMutex_);
    pushHandlers_[route] = std::move(callback);
}

void MessageHandler::removePushHandler(const std::string& route) {
    std::lock_guard<std::mutex> lock(pushMutex_);
    pushHandlers_.erase(route);
}

void MessageHandler::setErrorCallback(ErrorCallback callback) {
    onError_ = std::move(callback);
}

void MessageHandler::handleResponse(uint32_t requestId, const json& data) {
    std::lock_guard<std::mutex> lock(requestMutex_);
    
    auto it = pendingRequests_.find(requestId);
    if (it != pendingRequests_.end()) {
        // 调用回调函数
        it->second(data);
        
        // 移除已处理的请求
        pendingRequests_.erase(it);
        
        std::cout << "✅ 处理响应: 请求ID " << requestId << std::endl;
    } else {
        std::cerr << "⚠️ 收到未知请求ID的响应: " << requestId << std::endl;
    }
}

void MessageHandler::handlePush(const std::string& route, const json& data) {
    std::lock_guard<std::mutex> lock(pushMutex_);
    
    auto it = pushHandlers_.find(route);
    if (it != pushHandlers_.end()) {
        it->second(data);
        std::cout << "✅ 处理推送消息: " << route << std::endl;
    } else {
        std::cout << "📢 收到推送消息: " << route << " -> " << data.dump() << std::endl;
    }
}

void MessageHandler::handleDataMessage(const json& message) {
    // 简化处理：所有消息都作为推送处理
    if (message.contains("route")) {
        std::string route = message["route"];
        handlePush(route, message);
    } else {
        handlePush("unknown", message);
    }
}