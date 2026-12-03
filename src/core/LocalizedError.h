#pragma once

#include <string>

namespace awake {

// Keep both messages in snapshots so a language change can re-render an earlier error.
struct LocalizedError {
    std::string zh;
    std::string en;

    bool empty() const { return zh.empty(); }
    const std::string& text(bool chinese) const { return chinese ? zh : en; }
};

} // namespace awake
