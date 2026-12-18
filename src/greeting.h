#pragma once

#include <string>
#include <string_view>

inline std::string greet(std::string_view name) {
    if (name.empty()) return "Hello!";
    return "Hello, " + std::string(name) + "!";
}
