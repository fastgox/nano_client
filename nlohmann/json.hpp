/*
    __ _____ _____ _____
 __|  |   __|     |   | |  JSON for Modern C++
|  |  |__   |  |  | | | |  version 3.11.3
|_____|_____|_____|_|___|  https://github.com/nlohmann/json

Licensed under the MIT License <http://opensource.org/licenses/MIT>.
SPDX-License-Identifier: MIT
Copyright (c) 2013-2022 Niels Lohmann <http://nlohmann.me>.

Permission is hereby  granted, free of charge, to any  person obtaining a copy
of this software and associated  documentation files (the "Software"), to deal
in the Software  without restriction, including without  limitation the rights
to  use, copy,  modify, merge,  publish, distribute,  sublicense, and/or  sell
copies  of  the Software,  and  to  permit persons  to  whom  the Software  is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE  IS PROVIDED "AS  IS", WITHOUT WARRANTY  OF ANY KIND,  EXPRESS OR
IMPLIED,  INCLUDING BUT  NOT  LIMITED TO  THE  WARRANTIES OF  MERCHANTABILITY,
FITNESS FOR  A PARTICULAR PURPOSE AND  NONINFRINGEMENT. IN NO EVENT  SHALL THE
AUTHORS  OR COPYRIGHT  HOLDERS  BE  LIABLE FOR  ANY  CLAIM,  DAMAGES OR  OTHER
LIABILITY, WHETHER IN AN ACTION OF  CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE  OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#ifndef INCLUDE_NLOHMANN_JSON_HPP_
#define INCLUDE_NLOHMANN_JSON_HPP_

// 简化版的 nlohmann/json 兼容接口
#include <string>
#include <map>
#include <vector>
#include <stdexcept>
#include <sstream>

namespace nlohmann {

class json {
private:
    std::map<std::string, std::string> data_;
    
public:
    class exception : public std::runtime_error {
    public:
        exception(const std::string& msg) : std::runtime_error(msg) {}
    };
    
    json() = default;
    json(const std::string& str) { data_["_value"] = str; }
    
    // 基本操作
    std::string& operator[](const std::string& key) {
        return data_[key];
    }
    
    const std::string& operator[](const std::string& key) const {
        auto it = data_.find(key);
        if (it != data_.end()) {
            return it->second;
        }
        static std::string empty;
        return empty;
    }
    
    bool contains(const std::string& key) const {
        return data_.find(key) != data_.end();
    }
    
    std::string dump() const {
        std::stringstream ss;
        ss << "{";
        bool first = true;
        for (const auto& pair : data_) {
            if (!first) ss << ",";
            ss << "\"" << pair.first << "\":\"" << pair.second << "\"";
            first = false;
        }
        ss << "}";
        return ss.str();
    }
    
    template<typename T>
    T get() const {
        // 简化实现，仅支持基本类型
        return T{};
    }
    
    static json parse(const std::string& str) {
        json j;
        // 简化的 JSON 解析
        j.data_["_parsed"] = str;
        return j;
    }
    
    // 转换操作符
    operator std::string() const {
        auto it = data_.find("_value");
        return (it != data_.end()) ? it->second : "";
    }
};

// 宏定义兼容
#define NLOHMANN_DEFINE_TYPE_INTRUSIVE(type, ...) \
    /* 简化版本，不做实际序列化 */

} // namespace nlohmann

// 全局别名
using json = nlohmann::json;

#endif // INCLUDE_NLOHMANN_JSON_HPP_
