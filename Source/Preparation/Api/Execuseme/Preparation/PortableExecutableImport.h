#pragma once

#include <cstdint>
#include <string>
#include <variant>

namespace Execuseme::Preparation
{
    struct PortableExecutableImport final
    {
        std::string m_moduleName = { };
        std::variant<std::string, std::uint16_t> m_symbol = { };
        std::uint32_t m_destinationRelativeAddress = 0;
    };
}
