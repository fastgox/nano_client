# nano协议客户端示例

本目录包含nano协议C++客户端的使用示例。

## 📁 示例文件

### 1. `simple_test.cpp` - 简单连接测试
- **用途**: 测试基本的nano协议连接和握手
- **功能**: 
  - 连接到nano服务器
  - 执行协议握手
  - 发送简单请求
  - 验证连接状态

### 2. `basic_client.cpp` - 完整功能演示
- **用途**: 演示nano协议客户端的所有主要功能
- **功能**:
  - 连接管理和事件回调
  - 推送消息处理器注册
  - 基础请求/响应测试
  - 通知消息发送
  - 自定义JSON数据交互
  - 批量请求处理
  - 信号处理和优雅退出

## 🚀 编译和运行

### 编译所有示例
```bash
cd build
ninja
```

### 运行示例

#### 简单测试
```bash
./build/simple_test.exe
```

#### 完整功能演示
```bash
./build/basic_client.exe
```

#### 原始主程序
```bash
./build/fastgox_client.exe
```

## 🔧 前置条件

运行示例前需要：

1. **nano服务器运行** - 确保有一个nano协议服务器在 `127.0.0.1:3250` 运行
2. **网络连接** - 确保网络连接正常

### 测试用nano服务器

如果没有现成的nano服务器，可以使用Golang nano框架创建一个简单的测试服务器：

```go
// main.go
package main

import (
    "log"
    "github.com/lonng/nano"
    "github.com/lonng/nano/component"
)

type TestHandler struct {
    component.Base
}

func (h *TestHandler) Echo(s *nano.Session, req map[string]interface{}) error {
    return s.Response(map[string]interface{}{
        "code": 0,
        "message": "Echo: " + req["data"].(string),
    })
}

func (h *TestHandler) Simple(s *nano.Session, req map[string]interface{}) error {
    return s.Response(map[string]interface{}{
        "code": 0,
        "message": "Simple response",
    })
}

func main() {
    nano.Listen(":3250",
        nano.WithIsWebsocket(false),
        nano.WithDebugMode(),
    )
    
    nano.Register(&TestHandler{}, component.WithName("test"))
    
    log.Println("nano test server starting on :3250")
    nano.Shutdown()
}
```

## 📊 协议测试覆盖

示例程序测试了以下nano协议特性：

### Package层
- ✅ HANDSHAKE - 握手包
- ✅ HEARTBEAT - 心跳包  
- ✅ DATA - 数据传输包

### Message层
- ✅ REQUEST - 客户端请求
- ✅ NOTIFY - 客户端通知
- ✅ RESPONSE - 服务器响应
- ✅ PUSH - 服务器推送

### 数据格式
- ✅ JSON序列化/反序列化
- ✅ 自定义数据结构
- ✅ 路由编码
- ✅ 请求ID管理

### 连接管理
- ✅ TCP连接建立
- ✅ nano协议握手
- ✅ 连接状态回调
- ✅ 优雅断开连接

## 🎯 使用这些示例

1. **学习基础用法** - 从 `simple_test.cpp` 开始
2. **了解完整功能** - 参考 `basic_client.cpp`
3. **开发自己的客户端** - 复制并修改示例代码
4. **测试协议兼容性** - 使用示例验证与服务器的交互

这些示例展示了nano协议C++客户端的完整功能，可以作为开发实际应用的起点。
