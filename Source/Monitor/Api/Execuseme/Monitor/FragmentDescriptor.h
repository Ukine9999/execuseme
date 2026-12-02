#pragma once

#include <cstddef>
#include <cstdint>

namespace Execuseme::Monitor
{
    struct FragmentDescriptor final
    {
        const std::byte* m_bytes = nullptr;
        std::uint64_t m_size = 0;
        std::uint64_t m_generation = 0;
    };
}
