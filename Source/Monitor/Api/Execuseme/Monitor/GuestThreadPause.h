#pragma once

#include <Execuseme/Monitor/GuestExecutionContext.h>

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace Execuseme::Monitor
{
    struct GuestThreadPause final
    {
        static constexpr std::uint32_t CountMask = 0x7f;
        static constexpr std::uint32_t Parked = 0x100;

        std::atomic<std::uint32_t> m_state = 0;
        std::atomic<GuestExecutionContext*> m_context = nullptr;
        std::int32_t (*m_waitForChange)(volatile void*, void*, std::size_t, std::uint32_t) = nullptr;
        void (*m_wakeWaiters)(void*) = nullptr;
    };

    static_assert(offsetof(GuestThreadPause, m_context) == 8);
    static_assert(offsetof(GuestThreadPause, m_waitForChange) == 16);
    static_assert(offsetof(GuestThreadPause, m_wakeWaiters) == 24);
}
