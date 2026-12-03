#include "platform/ExecutionStateBackend.h"

#include <windows.h>

namespace awake {
namespace {

std::string lastErrorText()
{
    const DWORD code = ::GetLastError();
    if (code == 0)
        return "SetThreadExecutionState() = 0";
    return "SetThreadExecutionState() = 0 (Win32: " + std::to_string(code) + ")";
}

} // namespace

bool ExecutionStateBackend::apply(bool displayRequired, std::string& error)
{
    EXECUTION_STATE flags = ES_CONTINUOUS | ES_SYSTEM_REQUIRED;
    if (displayRequired)
        flags |= ES_DISPLAY_REQUIRED;

    if (::SetThreadExecutionState(flags) == 0) {
        error = lastErrorText();
        return false;
    }
    return true;
}

bool ExecutionStateBackend::clear(std::string& error)
{
    if (::SetThreadExecutionState(ES_CONTINUOUS) == 0) {
        error = lastErrorText();
        return false;
    }
    return true;
}

} // namespace awake
