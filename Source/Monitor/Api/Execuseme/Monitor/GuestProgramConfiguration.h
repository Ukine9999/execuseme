#pragma once

#include <Execuseme/Monitor/ExecutableSlot.h>
#include <Execuseme/Monitor/GuestExecutionContext.h>
#include <Execuseme/Monitor/GuestFragmentDescriptor.h>
#include <Execuseme/Monitor/GuestThreadPause.h>

#include <cstddef>
#include <cstdint>

namespace Execuseme::Monitor
{
    struct GuestProgramConfiguration final
    {
        ExecutableSlot* m_slots = nullptr;
        std::uint64_t m_slotCount = 0;
        const GuestFragmentDescriptor* m_fragments = nullptr;
        std::uint64_t m_fragmentCount = 0;
        std::int32_t (*m_flushInstructionCache)(void*, const void*, std::size_t) = nullptr;
        void* m_processHandle = nullptr;
        GuestExecutionContext* m_context = nullptr;
        std::uint64_t m_completionInstructionPointer = 0;
        std::byte* m_dataPages = nullptr;
        std::uint64_t m_dataPageStride = 0;
        std::uint64_t m_dataPageSize = 0;
        std::uint64_t m_transitionLimit = 0;
        const std::uint64_t* m_nativeTargets = nullptr;
        std::uint64_t m_nativeTargetCount = 0;
        GuestThreadPause* m_threadPause = nullptr;
    };

    static_assert(sizeof(GuestProgramConfiguration) == 120);
    static_assert(offsetof(GuestProgramConfiguration, m_context) == 48);
    static_assert(offsetof(GuestProgramConfiguration, m_dataPages) == 64);
    static_assert(offsetof(GuestProgramConfiguration, m_threadPause) == 112);
}
