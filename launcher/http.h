// http.h - one request to the server of the community's maps (community.cpp). The updater's own downloads are in
// update_impl.h; the code is beside them (update.cpp on Windows, linux/update_linux.cpp on Linux and macOS).
#pragma once
#include <atomic>
#include <cstddef>
#include <string>

namespace http {
struct Reply {
    int status = 0;     // 0: no answer
    std::string body;   // of any status, at most the cap asked for
};
// method: GET, POST, PUT or DELETE. url: https, or this machine's http (the tests). token: "" none, else sent as Bearer.
// json: what body is (else plain bytes). Redirects are not followed: the token would go with them. done: bytes that came.
// False if there was no whole answer. On a worker thread only.
bool send(const std::string& method, const std::string& url, const std::string& token, const std::string& body, bool json,
          size_t cap, Reply& out, std::atomic<long long>* done = nullptr);
} // namespace http
