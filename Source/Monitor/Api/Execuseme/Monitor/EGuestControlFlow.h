#pragma once

#include <cstdint>

namespace Execuseme::Monitor
{
    enum class EGuestControlFlow : std::uint8_t
    {
        FALLTHROUGH,
        JUMP,
        CONDITIONAL_JUMP,
        CALL,
        RETURN,
        SYSTEM_CALL
    };
}
