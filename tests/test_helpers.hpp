#pragma once

#include <foluma/plan.hpp>
#include <fstream>
#include <sstream>
inline std::string fixture()
{
    std::ifstream f(std::string(FOLUMA_FIXTURES) + "/release-plan.md", std::ios::binary);
    if (!f) {
        throw std::runtime_error("fixture unavailable");
    }
    return {std::istreambuf_iterator<char>(f), {}};
}
inline std::string replaced(std::string s, const std::string &a, const std::string &b)
{
    auto p = s.find(a);
    if (p == std::string::npos) {
        throw std::runtime_error("bad fixture replacement");
    }
    s.replace(p, a.size(), b);
    return s;
}
