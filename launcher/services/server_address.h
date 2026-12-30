// server_address.h - the project's server, which has the community's maps, the accounts and the problem reports.
#pragma once
#include <string>

std::string server_address(); // "https://...", without a slash at its end
bool server_is_a_test();      // TB_MAPS_SERVER names one on this machine (test harness)
