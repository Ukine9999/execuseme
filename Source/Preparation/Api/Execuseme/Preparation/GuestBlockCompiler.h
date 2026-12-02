#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include <Execuseme/Preparation/CompiledGuestBlock.h>

namespace Execuseme::Preparation
{
    class GuestBlockCompiler final
    {
    public:
        [[nodiscard]] CompiledGuestBlock Compile(std::span<const std::byte> source, std::uint64_t originalAddress, std::size_t maximumCodeBytes) const;
    };
}
