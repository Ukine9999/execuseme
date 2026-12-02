#pragma once

#include <cstdint>
#include <vector>

namespace Execuseme::Preparation
{
    struct PortableExecutableTls final
    {
        std::uint32_t m_templateRelativeAddress = 0;
        std::uint32_t m_templateSize = 0;
        std::uint32_t m_zeroFillSize = 0;
        std::uint32_t m_alignment = 0;
        std::uint32_t m_indexRelativeAddress = 0;
        std::uint32_t m_callbackTableRelativeAddress = 0;
        std::vector<std::uint32_t> m_callbackRelativeAddresses = { };
    };
}
