// Http.h - WinHTTP 同步 GET
#pragma once
#include "pch.h"

namespace Http {

struct Response {
    long status = 0;
    std::string body;
    bool transportOk = false;
};

// 只做 GET：定位只需要拉一个 JSON，用不到自定义方法 / 请求头 / 请求体
bool Get(const std::string& url, Response& res, int timeoutMs = 6000);

} // namespace Http