#pragma once

#include <cstddef>
#include <cstdint>

namespace Execuseme::Monitor
{
    struct GuestExecutionContext;

    struct GuestSlotBinding final
    {
        GuestExecutionContext* m_context = nullptr;
        std::uint64_t m_savedAccumulator = 0;
        std::uint64_t m_nextInstructionPointer = 0;
        std::uint64_t m_takenInstructionPointer = 0;
        std::uint8_t m_branchTaken = 0;
        const void* m_exitAddress = nullptr;
        std::uint64_t m_returnInstructionPointer = 0;
        std::uint64_t m_savedScratchRegister = 0;
    };

    static_assert(sizeof(GuestSlotBinding) == 64);
    static_assert(offsetof(GuestSlotBinding, m_savedAccumulator) == 8);
    static_assert(offsetof(GuestSlotBinding, m_branchTaken) == 32);
    static_assert(offsetof(GuestSlotBinding, m_exitAddress) == 40);
}
