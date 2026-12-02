#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

#include <Execuseme/Preparation/PortableExecutableImage.h>

namespace Execuseme::Preparation
{
    class HelperImage final
    {
    public:
        explicit HelperImage(std::vector<std::byte> bytes);
        [[nodiscard]] std::vector<std::byte> Extract(std::string_view exportName) const;

    private:
        PortableExecutableImage m_image;
    };
}
