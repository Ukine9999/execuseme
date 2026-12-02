#pragma once

#include <Execuseme/Monitor/EGuestControlFlow.h>
#include <Execuseme/Monitor/GuestCodeFixup.h>

#include <cstddef>
#include <cstdint>

namespace Execuseme::Monitor
{
    struct GuestFragmentDescriptor final
    {
        const std::byte* m_code = nullptr;
        std::uint64_t m_codeSize = 0;
        const GuestCodeFixup* m_fixups = nullptr;
        std::uint64_t m_fixupCount = 0;
        const std::uint64_t* m_literals = nullptr;
        std::uint64_t m_literalCount = 0;
        std::uint64_t m_nextInstructionPointer = 0;
        std::uint64_t m_takenInstructionPointer = 0;
        std::uint64_t m_returnInstructionPointer = 0;
        std::uint64_t m_originalInstructionPointer = 0;
        EGuestControlFlow m_controlFlow = { EGuestControlFlow::FALLTHROUGH };
        std::uint32_t m_returnStackAdjustment = 0;
    };

    static_assert(sizeof(GuestFragmentDescriptor) == 88);
    static_assert(offsetof(GuestFragmentDescriptor, m_controlFlow) == 80);
    static_assert(offsetof(GuestFragmentDescriptor, m_returnStackAdjustment) == 84);
}
