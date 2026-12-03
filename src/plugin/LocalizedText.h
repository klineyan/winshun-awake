#pragma once

#include <string>

namespace awake {

class LocalizedText {
public:
    explicit LocalizedText(bool chinese) : m_chinese(chinese) {}

    bool chinese() const { return m_chinese; }

    std::string operator()(const char* zh, const char* en) const
    {
        return m_chinese ? zh : en;
    }

    const char* separator() const { return m_chinese ? "；" : "; "; }

private:
    bool m_chinese;
};

} // namespace awake
