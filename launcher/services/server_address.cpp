// server_address.cpp - see server_address.h
#include "server_address.h"
#include <cstdlib>

// test harness: TB_MAPS_SERVER=http://127.0.0.1:<port> answers in the server's place (this machine only)
static std::string test_server() {
    const char* s = getenv("TB_MAPS_SERVER");
    const std::string pre = "http://127.0.0.1:";
    if (!s || std::string(s).rfind(pre, 0) != 0) return "";
    const int port = atoi(s + pre.size());
    return port > 0 && port <= 65535 ? pre + std::to_string(port) : "";
}

bool server_is_a_test() { return !test_server().empty(); }

std::string server_address() {
    const std::string test = test_server();
    return test.empty() ? "https://maps.tbonline.it" : test;
}
