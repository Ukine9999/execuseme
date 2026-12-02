#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <Execuseme/Preparation/PortableExecutableImport.h>
#include <Execuseme/Preparation/PortableExecutableTls.h>

namespace Execuseme::Preparation
{
    class PortableExecutableImage final
    {
    public:
        explicit PortableExecutableImage(std::vector<std::byte> bytes);
        [[nodiscard]] std::uint64_t PreferredBase() const;
        [[nodiscard]] std::uint32_t EntryPointRelativeAddress() const;
        [[nodiscard]] std::uint32_t ImageSize() const;
        [[nodiscard]] std::vector<std::byte> MapImage(std::uint64_t mappedBase) const;
        [[nodiscard]] std::vector<PortableExecutableImport> ReadImports() const;
        [[nodiscard]] std::optional<PortableExecutableTls> ReadTls() const;
        [[nodiscard]] std::span<const std::byte> FileBackedExport(std::string_view exportName, std::uint32_t& relativeAddress) const;
        [[nodiscard]] bool RelocationOverlaps(std::uint32_t relativeAddress, std::size_t size) const;

    private:
        struct Section final
        {
            std::uint32_t m_virtualAddress = 0;
            std::uint32_t m_mappedSize = 0;
            std::uint32_t m_rawOffset = 0;
            std::uint32_t m_rawSize = 0;
            std::uint32_t m_characteristics = 0;
        };

        [[nodiscard]] std::span<const std::byte> At(std::uint32_t relativeAddress) const;
        void CopyFileBackedRange(std::uint64_t relativeAddress, std::span<std::byte> destination) const;
        template <typename Value> [[nodiscard]] Value ReadImageValue(std::uint64_t relativeAddress) const;
        [[nodiscard]] std::string StringAt(std::uint32_t relativeAddress) const;
        [[nodiscard]] std::uint32_t FindExport(std::string_view exportName) const;
        [[nodiscard]] const Section* FindSection(std::uint64_t relativeAddress, std::uint64_t size) const;

        std::vector<std::byte> m_bytes = { };
        std::vector<Section> m_sections = { };
        std::vector<std::uint32_t> m_relocations = { };
        std::uint64_t m_preferredBase = 0;
        std::uint32_t m_imageSize = 0;
        std::uint32_t m_entryPointRelativeAddress = 0;
        std::uint32_t m_headerSize = 0;
        std::uint32_t m_exportAddress = 0;
        std::uint32_t m_exportSize = 0;
        std::uint32_t m_importAddress = 0;
        std::uint32_t m_importSize = 0;
        std::uint32_t m_tlsAddress = 0;
        std::uint32_t m_tlsSize = 0;
        bool m_canRebase = false;
    };
}
