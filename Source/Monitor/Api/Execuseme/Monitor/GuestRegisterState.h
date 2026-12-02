#pragma once

#include <cstddef>
#include <cstdint>

namespace Execuseme::Monitor
{
    struct GuestRegisterState final
    {
        std::uint64_t m_integerRegisters[16] = { };
        std::uint64_t m_instructionPointer = 0;
        std::uint64_t m_flags = 0x202;
    };

    static_assert(sizeof(GuestRegisterState) == 144);
    static_assert(offsetof(GuestRegisterState, m_instructionPointer) == 128);
    static_assert(offsetof(GuestRegisterState, m_flags) == 136);
}
