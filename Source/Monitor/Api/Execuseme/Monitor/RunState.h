#pragma once

#include <cstdint>
#include <limits>

namespace Execuseme::Monitor
{
    struct RunState final
    {
        std::uint64_t m_nextFragmentIndex = std::numeric_limits<std::uint64_t>::max();
        void* m_arguments = nullptr;
        std::uint64_t m_executedFragments = 0;
        std::uint64_t m_cacheFills = 0;
    };
}
