#pragma once

#include <cstdint>

namespace Execuseme::Monitor
{
    enum class EGuestExecutionResult : std::uint32_t
    {
        COMPLETE = 0,
        UNKNOWN_TARGET = 1,
        INVALID_FRAGMENT = 2,
        INSUFFICIENT_CAPACITY = 3,
        FLUSH_FAILED = 4
    };
}
