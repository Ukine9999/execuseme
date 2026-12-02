#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace Execuseme::Monitor
{
    struct ExecutableSlot final
    {
        std::byte* m_code = nullptr;
        std::uint64_t m_capacity = 0;
        const std::byte* m_cachedSource = nullptr;
        std::uint64_t m_cachedGeneration = 0;
        std::uint64_t m_cachedSize = 0;
        std::atomic<std::uint32_t> m_lock = 0;
    };
}
