#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <Execuseme/Monitor/EGuestControlFlow.h>
#include <Execuseme/Monitor/GuestCodeFixup.h>
#include <Execuseme/Monitor/GuestInstructionMapping.h>

namespace Execuseme::Preparation
{
    struct CompiledGuestBlock final
    {
        std::vector<std::byte> m_code = { };
        std::vector<Monitor::GuestCodeFixup> m_fixups = { };
        std::vector<std::uint64_t> m_literals = { };
        std::vector<Monitor::GuestInstructionMapping> m_mappings = { };
        std::uint64_t m_nextInstructionPointer = 0;
        std::uint64_t m_takenInstructionPointer = 0;
        std::uint64_t m_returnInstructionPointer = 0;
        std::uint32_t m_sourceSize = 0;
        std::uint32_t m_returnStackAdjustment = 0;
        Monitor::EGuestControlFlow m_controlFlow = { Monitor::EGuestControlFlow::FALLTHROUGH };
        bool m_indirectTarget = false;
    };
}
