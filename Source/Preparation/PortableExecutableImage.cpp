#include <Execuseme/Preparation/PortableExecutableImage.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>

namespace Execuseme::Preparation
{
    template <typename Value> Value ReadValue(std::span<const std::byte> bytes, std::size_t offset = 0)
    {
        if (offset > bytes.size() || sizeof(Value) > bytes.size() - offset)
            throw std::runtime_error("Truncated PE structure");

        auto value = Value();
        std::memcpy(&value, bytes.data() + offset, sizeof(Value));
        return value;
    }

    PortableExecutableImage::PortableExecutableImage(std::vector<std::byte> bytes) : m_bytes(std::move(bytes))
    {
        const auto fileBytes = std::span<const std::byte>(m_bytes);
        const auto dosHeader = ReadValue<IMAGE_DOS_HEADER>(fileBytes);
        if (dosHeader.e_magic != IMAGE_DOS_SIGNATURE || dosHeader.e_lfanew < 0)
            throw std::runtime_error("Invalid DOS header");

        const auto headerOffset = static_cast<std::size_t>(dosHeader.e_lfanew);
        if (ReadValue<std::uint32_t>(fileBytes, headerOffset) != IMAGE_NT_SIGNATURE)
            throw std::runtime_error("Invalid PE signature");

        const auto fileHeader = ReadValue<IMAGE_FILE_HEADER>(fileBytes, headerOffset + 4);
        if (fileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            fileHeader.SizeOfOptionalHeader < offsetof(IMAGE_OPTIONAL_HEADER64, DataDirectory))
            throw std::runtime_error("Expected an AMD64 PE32+ image");

        const auto optionalOffset = headerOffset + 4 + sizeof(IMAGE_FILE_HEADER);
        if (optionalOffset > fileBytes.size() || fileHeader.SizeOfOptionalHeader > fileBytes.size() - optionalOffset)
            throw std::runtime_error("Truncated PE optional header");

        auto optionalHeader = IMAGE_OPTIONAL_HEADER64();
        std::memcpy(&optionalHeader, fileBytes.data() + optionalOffset,
                    std::min(sizeof(optionalHeader), static_cast<std::size_t>(fileHeader.SizeOfOptionalHeader)));
        const auto availableDirectories =
            (fileHeader.SizeOfOptionalHeader - offsetof(IMAGE_OPTIONAL_HEADER64, DataDirectory)) /
            sizeof(IMAGE_DATA_DIRECTORY);
        if (optionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            optionalHeader.NumberOfRvaAndSizes > availableDirectories)
            throw std::runtime_error("Invalid PE32+ optional header");

        const auto fileAlignment = optionalHeader.FileAlignment;
        const auto sectionAlignment = optionalHeader.SectionAlignment;
        if (!std::has_single_bit(fileAlignment) || !std::has_single_bit(sectionAlignment) ||
            sectionAlignment < fileAlignment || (sectionAlignment < 4096 && sectionAlignment != fileAlignment))
            throw std::runtime_error("Invalid PE image alignment");

        m_headerSize = optionalHeader.SizeOfHeaders;
        m_imageSize = optionalHeader.SizeOfImage;
        m_preferredBase = optionalHeader.ImageBase;
        m_entryPointRelativeAddress = optionalHeader.AddressOfEntryPoint;
        if (optionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_EXPORT)
        {
            m_exportAddress = optionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress;
            m_exportSize = optionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].Size;
        }
        if (optionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_IMPORT)
        {
            m_importAddress = optionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
            m_importSize = optionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].Size;
        }
        if (optionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_TLS)
        {
            m_tlsAddress = optionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS].VirtualAddress;
            m_tlsSize = optionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS].Size;
        }

        const auto sectionsOffset = optionalOffset + fileHeader.SizeOfOptionalHeader;
        const auto sectionsSize = static_cast<std::size_t>(fileHeader.NumberOfSections) * sizeof(IMAGE_SECTION_HEADER);
        if (m_headerSize > m_bytes.size() || m_headerSize > m_imageSize || sectionsOffset > m_headerSize ||
            sectionsSize > m_headerSize - sectionsOffset)
            throw std::runtime_error("Invalid PE image header extent");

        for (std::uint32_t sectionIndex = 0; sectionIndex < fileHeader.NumberOfSections; ++sectionIndex)
        {
            const auto source = ReadValue<IMAGE_SECTION_HEADER>(
                fileBytes, sectionsOffset + sectionIndex * sizeof(IMAGE_SECTION_HEADER));
            if (source.PointerToRawData > m_bytes.size() ||
                source.SizeOfRawData > m_bytes.size() - source.PointerToRawData)
                throw std::runtime_error("Truncated PE section");

            if (source.SizeOfRawData != 0 &&
                (source.PointerToRawData == 0 || source.PointerToRawData % fileAlignment != 0 ||
                 (sectionAlignment < 4096 && source.PointerToRawData != source.VirtualAddress)))
                throw std::runtime_error("Invalid PE raw section alignment");

            const auto alignedRawSize = (static_cast<std::uint64_t>(source.SizeOfRawData) + fileAlignment - 1) &
                                        ~(static_cast<std::uint64_t>(fileAlignment) - 1);
            const auto mappedSize = std::max<std::uint64_t>(source.Misc.VirtualSize, alignedRawSize);
            auto section = Section();
            section.m_virtualAddress = source.VirtualAddress;
            section.m_rawOffset = source.PointerToRawData;
            section.m_characteristics = source.Characteristics;
            if (mappedSize != 0 && section.m_virtualAddress % sectionAlignment != 0)
                throw std::runtime_error("Invalid PE virtual section alignment");

            if (mappedSize != 0 && (section.m_virtualAddress < m_headerSize || section.m_virtualAddress > m_imageSize ||
                                    mappedSize > m_imageSize - section.m_virtualAddress))
                throw std::runtime_error("Invalid PE virtual section extent");

            section.m_mappedSize = static_cast<std::uint32_t>(mappedSize);
            section.m_rawSize = static_cast<std::uint32_t>(
                std::min<std::uint64_t>(alignedRawSize, m_bytes.size() - source.PointerToRawData));
            m_sections.push_back(section);
        }

        std::sort(m_sections.begin(), m_sections.end(), [](const Section& left, const Section& right)
                  { return left.m_virtualAddress < right.m_virtualAddress; });
        std::uint32_t previousEnd = m_headerSize;
        bool entryMapped = m_entryPointRelativeAddress == 0;
        for (const auto& section : m_sections)
        {
            if (section.m_mappedSize == 0)
                continue;

            if (section.m_virtualAddress < previousEnd)
                throw std::runtime_error("Overlapping PE virtual sections");

            previousEnd = section.m_virtualAddress + section.m_mappedSize;
            if ((section.m_characteristics & IMAGE_SCN_MEM_EXECUTE) != 0 &&
                m_entryPointRelativeAddress >= section.m_virtualAddress && m_entryPointRelativeAddress < previousEnd)
                entryMapped = true;
        }
        if (!entryMapped)
            throw std::runtime_error("PE entry point is outside executable source sections");

        if (optionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_BASERELOC)
        {
            const auto directory = optionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
            if (directory.Size != 0)
            {
                if (directory.VirtualAddress > m_imageSize || directory.Size > m_imageSize - directory.VirtualAddress)
                    throw std::runtime_error("Truncated PE relocation directory");

                m_canRebase = (fileHeader.Characteristics & IMAGE_FILE_RELOCS_STRIPPED) == 0;
                std::size_t offset = 0;
                while (offset < directory.Size)
                {
                    if (directory.Size - offset < sizeof(IMAGE_BASE_RELOCATION))
                        throw std::runtime_error("Truncated PE relocation directory");

                    const auto blockAddress = static_cast<std::uint64_t>(directory.VirtualAddress) + offset;
                    const auto block = ReadImageValue<IMAGE_BASE_RELOCATION>(blockAddress);
                    if (block.SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION) ||
                        block.SizeOfBlock > directory.Size - offset || (block.SizeOfBlock & 1) != 0)
                        throw std::runtime_error("Invalid PE relocation block");

                    for (std::size_t entryOffset = sizeof(IMAGE_BASE_RELOCATION); entryOffset < block.SizeOfBlock;
                         entryOffset += 2)
                    {
                        const auto entry = ReadImageValue<std::uint16_t>(blockAddress + entryOffset);
                        const auto kind = entry >> 12;
                        if (kind == IMAGE_REL_BASED_ABSOLUTE)
                            continue;
                        if (kind != IMAGE_REL_BASED_DIR64 ||
                            block.VirtualAddress > std::numeric_limits<std::uint32_t>::max() - (entry & 0xfff))
                            throw std::runtime_error("Unsupported PE relocation");

                        const auto address = block.VirtualAddress + (entry & 0xfff);
                        if (address > m_imageSize || sizeof(std::uint64_t) > m_imageSize - address)
                            throw std::runtime_error("PE relocation is outside the image");

                        m_relocations.push_back(address);
                    }
                    offset += block.SizeOfBlock;
                }
            }
        }
    }

    std::span<const std::byte> PortableExecutableImage::At(std::uint32_t relativeAddress) const
    {
        if (relativeAddress < m_headerSize)
            return std::span<const std::byte>(m_bytes).subspan(relativeAddress, m_headerSize - relativeAddress);

        for (const auto& section : m_sections)
        {
            if (relativeAddress < section.m_virtualAddress)
                continue;

            const auto displacement = relativeAddress - section.m_virtualAddress;
            if (displacement < section.m_rawSize)
                return std::span<const std::byte>(m_bytes).subspan(
                    static_cast<std::size_t>(section.m_rawOffset) + displacement, section.m_rawSize - displacement);
        }

        throw std::runtime_error("Unmapped PE address");
    }

    void PortableExecutableImage::CopyFileBackedRange(std::uint64_t relativeAddress, std::span<std::byte> destination) const
    {
        if (relativeAddress > m_imageSize || destination.size() > m_imageSize - relativeAddress)
            throw std::runtime_error("PE metadata is outside the image");

        while (!destination.empty())
        {
            const auto bytes = At(static_cast<std::uint32_t>(relativeAddress));
            const auto count = std::min(destination.size(), bytes.size());
            std::memcpy(destination.data(), bytes.data(), count);
            relativeAddress += count;
            destination = destination.subspan(count);
        }
    }

    template <typename Value> Value PortableExecutableImage::ReadImageValue(std::uint64_t relativeAddress) const
    {
        auto value = Value();
        CopyFileBackedRange(relativeAddress, std::as_writable_bytes(std::span(&value, 1)));
        return value;
    }

    std::string PortableExecutableImage::StringAt(std::uint32_t relativeAddress) const
    {
        auto value = std::string();
        while (relativeAddress < m_imageSize)
        {
            const auto bytes = At(relativeAddress);
            const auto terminator = std::find(bytes.begin(), bytes.end(), std::byte(0));
            value.append(reinterpret_cast<const char*>(bytes.data()),
                         static_cast<std::size_t>(terminator - bytes.begin()));
            if (terminator != bytes.end())
                return value;

            relativeAddress += static_cast<std::uint32_t>(bytes.size());
        }
        throw std::runtime_error("Unterminated PE string");
    }

    std::uint32_t PortableExecutableImage::FindExport(std::string_view exportName) const
    {
        if (m_exportAddress == 0 || m_exportSize < sizeof(IMAGE_EXPORT_DIRECTORY))
            throw std::runtime_error("Missing or invalid export directory");

        const auto directory = ReadImageValue<IMAGE_EXPORT_DIRECTORY>(m_exportAddress);
        for (std::uint32_t nameIndex = 0; nameIndex < directory.NumberOfNames; ++nameIndex)
        {
            const auto nameAddress =
                ReadImageValue<std::uint32_t>(directory.AddressOfNames + static_cast<std::uint64_t>(nameIndex) * 4);
            if (StringAt(nameAddress) != exportName)
                continue;

            const auto ordinal = ReadImageValue<std::uint16_t>(directory.AddressOfNameOrdinals +
                                                               static_cast<std::uint64_t>(nameIndex) * 2);
            if (ordinal >= directory.NumberOfFunctions)
                throw std::runtime_error("Invalid PE export ordinal");

            const auto functionAddress =
                ReadImageValue<std::uint32_t>(directory.AddressOfFunctions + static_cast<std::uint64_t>(ordinal) * 4);
            if (functionAddress >= m_exportAddress && functionAddress - m_exportAddress < m_exportSize)
                throw std::runtime_error("Forwarded helper export");

            const auto executable =
                std::any_of(m_sections.begin(), m_sections.end(),
                            [functionAddress](const Section& section)
                            {
                                return functionAddress >= section.m_virtualAddress &&
                                       functionAddress - section.m_virtualAddress < section.m_rawSize &&
                                       (section.m_characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
                            });
            if (!executable)
                throw std::runtime_error("Helper export is not executable code");

            return functionAddress;
        }

        throw std::runtime_error("Helper export not found");
    }

    std::uint64_t PortableExecutableImage::PreferredBase() const
    {
        return m_preferredBase;
    }

    const PortableExecutableImage::Section* PortableExecutableImage::FindSection(std::uint64_t relativeAddress, std::uint64_t size) const
    {
        for (const auto& section : m_sections)
        {
            if (relativeAddress < section.m_virtualAddress)
                break;

            const auto offset = relativeAddress - section.m_virtualAddress;
            if (offset < section.m_mappedSize && size <= section.m_mappedSize - offset)
                return &section;
        }
        return nullptr;
    }

    std::optional<PortableExecutableTls> PortableExecutableImage::ReadTls() const
    {
        if (m_tlsAddress == 0 && m_tlsSize == 0)
            return std::nullopt;

        if (m_tlsAddress == 0 || m_tlsAddress > m_imageSize || m_tlsSize > m_imageSize - m_tlsAddress ||
            m_tlsSize < sizeof(IMAGE_TLS_DIRECTORY64))
            throw std::runtime_error("Invalid PE TLS directory extent");

        const auto directory = ReadImageValue<IMAGE_TLS_DIRECTORY64>(m_tlsAddress);
        const auto relativeAddress = [this](std::uint64_t address)
        {
            if (address < m_preferredBase || address - m_preferredBase > m_imageSize)
                throw std::runtime_error("PE TLS address is outside the image");

            return static_cast<std::uint32_t>(address - m_preferredBase);
        };
        auto tls = PortableExecutableTls();
        if (directory.StartAddressOfRawData != 0 || directory.EndAddressOfRawData != 0)
        {
            tls.m_templateRelativeAddress = relativeAddress(directory.StartAddressOfRawData);
            const auto end = relativeAddress(directory.EndAddressOfRawData);
            if (end < tls.m_templateRelativeAddress)
                throw std::runtime_error("Invalid PE TLS template extent");

            tls.m_templateSize = end - tls.m_templateRelativeAddress;
            if (tls.m_templateSize != 0 && !FindSection(tls.m_templateRelativeAddress, tls.m_templateSize))
                throw std::runtime_error("PE TLS template is outside mapped sections");
        }
        tls.m_zeroFillSize = directory.SizeOfZeroFill;
        const auto alignment = (directory.Characteristics >> 20) & 15;
        if (alignment == 15)
            throw std::runtime_error("Invalid PE TLS alignment");

        tls.m_alignment = alignment == 0 ? 0 : 1u << (alignment - 1);
        tls.m_indexRelativeAddress = relativeAddress(directory.AddressOfIndex);
        if (!FindSection(tls.m_indexRelativeAddress, sizeof(std::uint32_t)))
            throw std::runtime_error("PE TLS index is outside mapped sections");

        if (directory.AddressOfCallBacks == 0)
            return tls;

        tls.m_callbackTableRelativeAddress = relativeAddress(directory.AddressOfCallBacks);
        for (auto callbackSlot = static_cast<std::uint64_t>(tls.m_callbackTableRelativeAddress);;
             callbackSlot += sizeof(std::uint64_t))
        {
            const auto callback = ReadImageValue<std::uint64_t>(callbackSlot);
            if (callback == 0)
                return tls;

            const auto callbackAddress = relativeAddress(callback);
            const auto section = FindSection(callbackAddress, 1);
            if (!section || (section->m_characteristics & IMAGE_SCN_MEM_EXECUTE) == 0)
                throw std::runtime_error("PE TLS callback is outside executable source sections");

            tls.m_callbackRelativeAddresses.push_back(callbackAddress);
        }
    }

    std::vector<PortableExecutableImport> PortableExecutableImage::ReadImports() const
    {
        auto imports = std::vector<PortableExecutableImport>();
        if (m_importAddress == 0 && m_importSize == 0)
            return imports;

        if (m_importAddress == 0 || m_importAddress > m_imageSize || m_importSize > m_imageSize - m_importAddress)
            throw std::runtime_error("Invalid PE import directory extent");

        const auto directoryEnd = static_cast<std::uint64_t>(m_importAddress) + m_importSize;
        for (auto descriptorAddress = static_cast<std::uint64_t>(m_importAddress);
             directoryEnd - descriptorAddress >= sizeof(IMAGE_IMPORT_DESCRIPTOR);
             descriptorAddress += sizeof(IMAGE_IMPORT_DESCRIPTOR))
        {
            const auto descriptor = ReadImageValue<IMAGE_IMPORT_DESCRIPTOR>(descriptorAddress);
            if (descriptor.OriginalFirstThunk == 0 && descriptor.TimeDateStamp == 0 && descriptor.ForwarderChain == 0 &&
                descriptor.Name == 0 && descriptor.FirstThunk == 0)
                return imports;

            if (descriptor.Name == 0 || descriptor.FirstThunk == 0)
                throw std::runtime_error("Invalid PE import descriptor");

            const auto moduleName = StringAt(descriptor.Name);
            if (moduleName.empty())
                throw std::runtime_error("Empty PE import module name");

            auto lookupAddress = static_cast<std::uint64_t>(
                descriptor.OriginalFirstThunk != 0 ? descriptor.OriginalFirstThunk : descriptor.FirstThunk);
            auto destinationAddress = static_cast<std::uint64_t>(descriptor.FirstThunk);
            for (;; lookupAddress += sizeof(std::uint64_t), destinationAddress += sizeof(std::uint64_t))
            {
                const auto symbol = ReadImageValue<std::uint64_t>(lookupAddress);
                if (symbol == 0)
                    break;

                if (!FindSection(destinationAddress, sizeof(std::uint64_t)))
                    throw std::runtime_error("PE import destination is outside mapped sections");

                auto entry = PortableExecutableImport();
                entry.m_moduleName = moduleName;
                entry.m_destinationRelativeAddress = static_cast<std::uint32_t>(destinationAddress);
                if ((symbol & IMAGE_ORDINAL_FLAG64) != 0)
                {
                    if ((symbol & ~(IMAGE_ORDINAL_FLAG64 | 0xffffull)) != 0)
                        throw std::runtime_error("Invalid PE import ordinal");

                    entry.m_symbol = static_cast<std::uint16_t>(symbol);
                }
                else
                {
                    constexpr auto NameOffset = offsetof(IMAGE_IMPORT_BY_NAME, Name);
                    if (symbol > m_imageSize || m_imageSize - symbol <= NameOffset)
                        throw std::runtime_error("Invalid PE import name address");

                    auto name = StringAt(static_cast<std::uint32_t>(symbol + NameOffset));
                    if (name.empty())
                        throw std::runtime_error("Empty PE import symbol name");

                    entry.m_symbol = std::move(name);
                }
                imports.push_back(std::move(entry));
            }
        }
        throw std::runtime_error("Unterminated PE import directory");
    }

    std::uint32_t PortableExecutableImage::EntryPointRelativeAddress() const
    {
        return m_entryPointRelativeAddress;
    }

    std::uint32_t PortableExecutableImage::ImageSize() const
    {
        return m_imageSize;
    }

    std::vector<std::byte> PortableExecutableImage::MapImage(std::uint64_t mappedBase) const
    {
        if (mappedBase != m_preferredBase && !m_canRebase)
            throw std::runtime_error("PE image cannot be rebased without relocations");

        auto image = std::vector<std::byte>(m_imageSize);
        std::memcpy(image.data(), m_bytes.data(), m_headerSize);
        for (const auto& section : m_sections)
            if (section.m_rawSize != 0)
                std::memcpy(image.data() + section.m_virtualAddress, m_bytes.data() + section.m_rawOffset,
                            section.m_rawSize);

        const auto difference = mappedBase - m_preferredBase;
        if (difference != 0)
        {
            for (const auto address : m_relocations)
            {
                const auto adjusted = ReadValue<std::uint64_t>(image, address) + difference;
                std::memcpy(image.data() + address, &adjusted, sizeof(adjusted));
            }
        }
        return image;
    }

    bool PortableExecutableImage::RelocationOverlaps(std::uint32_t relativeAddress, std::size_t size) const
    {
        if (size == 0)
            return false;

        for (const auto relocation : m_relocations)
        {
            if (relocation < relativeAddress)
            {
                if (static_cast<std::uint64_t>(relocation) + sizeof(std::uint64_t) > relativeAddress)
                    return true;
            }
            else if (relocation - relativeAddress < size)
                return true;
        }
        return false;
    }

    std::span<const std::byte> PortableExecutableImage::FileBackedExport(std::string_view exportName, std::uint32_t& relativeAddress) const
    {
        const auto functionAddress = FindExport(exportName);
        auto code = At(functionAddress);
        const auto directory = ReadImageValue<IMAGE_EXPORT_DIRECTORY>(m_exportAddress);
        for (std::uint32_t functionIndex = 0; functionIndex < directory.NumberOfFunctions; ++functionIndex)
        {
            const auto otherAddress = ReadImageValue<std::uint32_t>(directory.AddressOfFunctions +
                                                                    static_cast<std::uint64_t>(functionIndex) * 4);
            if (otherAddress > functionAddress && otherAddress - functionAddress < code.size())
                code = code.first(otherAddress - functionAddress);
        }
        relativeAddress = functionAddress;
        return code;
    }
}
