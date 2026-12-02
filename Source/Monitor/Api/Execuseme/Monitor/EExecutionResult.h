#pragma once

#include <cstdint>

namespace Execuseme::Monitor
{
    enum class EExecutionResult : std::uint32_t
    {
        SUCCESS = 0,
        INVALID_FRAGMENT_INDEX = 1,
        INVALID_FRAGMENT_SIZE = 2,
        INSUFFICIENT_CAPACITY = 3,
        CACHE_FLUSH_FAILED = 4
    };
}
