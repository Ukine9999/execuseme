#pragma once

#include <cstdint>

namespace Execuseme::Monitor
{
    struct GuestInstructionMapping final
    {
        std::uint64_t m_originalInstructionPointer = 0;
        std::uint32_t m_fragmentBegin = 0;
        std::uint32_t m_instructionBegin = 0;
        std::uint32_t m_instructionEnd = 0;
        std::uint32_t m_fragmentEnd = 0;
        std::uint8_t m_originalSize = 0;
        std::int8_t m_scratchRegister = -1;
    };

}
