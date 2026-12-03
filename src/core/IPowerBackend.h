#pragma once

#include <string>

namespace awake {

// 电源请求后端。实现必须保证调用发生在同一个线程。
class IPowerBackend {
public:
    virtual ~IPowerBackend() = default;

    // 申请保持唤醒；displayRequired 为真时同时保持屏幕常亮。
    virtual bool apply(bool displayRequired, std::string& error) = 0;

    // 释放本线程的全部保持唤醒请求。
    virtual bool clear(std::string& error) = 0;
};

} // namespace awake
