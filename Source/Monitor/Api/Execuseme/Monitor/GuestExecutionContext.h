#pragma once

#include <cstddef>
#include <cstdint>

#include <Execuseme/Monitor/GuestRegisterState.h>
#include <Execuseme/Monitor/GuestSlotBinding.h>

namespace Execuseme::Monitor
{
    struct GuestExecutionContext final
    {
        GuestRegisterState m_registers = { };
        std::byte* m_hostFloatingPointState = nullptr;
        std::byte* m_guestExtendedState = nullptr;
        std::uint64_t m_hostStackPointer = 0;
        GuestSlotBinding* m_slotBinding = nullptr;
        const void* m_slotEntry = nullptr;
        std::uint64_t m_extendedStateMask = 0;
        std::uint32_t m_useExtendedState = 0;
        const void* m_nativeTarget = nullptr;
        std::uint64_t m_nativeResumeInstructionPointer = 0;
        std::uint32_t (*m_getLastError)() = nullptr;
        void (*m_setLastError)(std::uint32_t) = nullptr;
        std::uint32_t m_guestLastError = 0;
        std::uint32_t m_hostLastError = 0;
    };

    static_assert(offsetof(GuestExecutionContext, m_hostFloatingPointState) == 144);
    static_assert(offsetof(GuestExecutionContext, m_guestExtendedState) == 152);
    static_assert(offsetof(GuestExecutionContext, m_hostStackPointer) == 160);
    static_assert(offsetof(GuestExecutionContext, m_slotBinding) == 168);
    static_assert(offsetof(GuestExecutionContext, m_slotEntry) == 176);
    static_assert(offsetof(GuestExecutionContext, m_extendedStateMask) == 184);
    static_assert(offsetof(GuestExecutionContext, m_useExtendedState) == 192);
    static_assert(offsetof(GuestExecutionContext, m_nativeTarget) == 200);
    static_assert(offsetof(GuestExecutionContext, m_nativeResumeInstructionPointer) == 208);
    static_assert(offsetof(GuestExecutionContext, m_getLastError) == 216);
    static_assert(offsetof(GuestExecutionContext, m_setLastError) == 224);
    static_assert(offsetof(GuestExecutionContext, m_guestLastError) == 232);
    static_assert(offsetof(GuestExecutionContext, m_hostLastError) == 236);
}
