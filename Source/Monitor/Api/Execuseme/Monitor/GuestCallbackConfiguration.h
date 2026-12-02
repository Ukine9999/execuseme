#pragma once

#include <Execuseme/Monitor/GuestProgramConfiguration.h>

#include <cstddef>
#include <cstdint>

namespace Execuseme::Monitor
{
    struct GuestCallbackConfiguration final
    {
        const GuestProgramConfiguration* m_program = nullptr;
        std::uint64_t m_guestEntry = 0;
        std::uint64_t m_guestArgument = 0;
        std::uint64_t m_extendedStateMask = 0;
        std::uint32_t (*m_getLastError)() = nullptr;
        void (*m_setLastError)(std::uint32_t) = nullptr;
        std::uint32_t m_extendedStateSize = 0;
        std::uint32_t m_guestStackSize = 0;
        std::uint32_t m_failureResult = 0;
    };

    static_assert(sizeof(GuestCallbackConfiguration) == 64);
    static_assert(offsetof(GuestCallbackConfiguration, m_extendedStateSize) == 48);
    static_assert(offsetof(GuestCallbackConfiguration, m_failureResult) == 56);
}
