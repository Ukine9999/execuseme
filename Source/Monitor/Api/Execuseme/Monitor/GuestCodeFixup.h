#pragma once

#include <cstdint>

namespace Execuseme::Monitor
{
    struct GuestCodeFixup final
    {
        std::uint32_t m_codeOffset = 0;
        std::uint32_t m_dataOffset = 0;
        std::uint32_t m_nextInstructionOffset = 0;
    };
}
