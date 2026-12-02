#pragma once

#include <cstddef>
#include <cstdint>

#include <Execuseme/Monitor/ExecutableSlot.h>
#include <Execuseme/Monitor/FragmentDescriptor.h>

namespace Execuseme::Monitor
{
    struct MonitorConfiguration final
    {
        ExecutableSlot* m_slots = nullptr;
        std::uint64_t m_slotCount = 0;
        const FragmentDescriptor* m_fragments = nullptr;
        std::uint64_t m_fragmentCount = 0;
        std::int32_t (*m_flushInstructionCache)(void*, const void*, std::size_t) = nullptr;
        void* m_processHandle = nullptr;
    };
}
