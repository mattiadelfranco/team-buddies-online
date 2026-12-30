// pc_facts.h - what this PC is made of, for the timing log and the problem reports: nothing that tells whose it is.
#pragma once
#include <string>

namespace pc_facts {
std::string processor();   // "AMD Ryzen 5 5600 6-Core Processor"; "?" when it does not say
unsigned threads();
std::string system();      // "Windows", "macOS", "Linux"
std::string system_version(); // "11 (26100)", "26.1", "Arch Linux"; "" when it does not say
int memory_mb();           // 0: not known
} // namespace pc_facts
