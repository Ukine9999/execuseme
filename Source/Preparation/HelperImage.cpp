#include <Execuseme/Preparation/HelperImage.h>

#include <Zydis/Zydis.h>

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace Execuseme::Preparation
{
    HelperImage::HelperImage(std::vector<std::byte> bytes) : m_image(std::move(bytes)) { }

    std::vector<std::byte> HelperImage::Extract(std::string_view exportName) const
    {
        std::uint32_t functionAddress = 0;
        const auto code = m_image.FileBackedExport(exportName, functionAddress);
        auto decoder = ZydisDecoder();
        if (!ZYAN_SUCCESS(ZydisDecoderInit(&decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64)))
            throw std::runtime_error("Decoder initialization failed");

        auto pending = std::vector<std::size_t>({ 0 });
        auto instructionStarts = std::vector<bool>(code.size(), false);
        auto occupied = std::vector<bool>(code.size(), false);
        std::size_t maximumEnd = 0;
        while (!pending.empty())
        {
            auto offset = pending.back();
            pending.pop_back();
            while (true)
            {
                if (offset >= code.size())
                    throw std::runtime_error("Helper falls outside file-backed code");
                if (instructionStarts[offset])
                    break;
                if (occupied[offset])
                    throw std::runtime_error("Overlapping helper instructions");

                auto instruction = ZydisDecodedInstruction();
                ZydisDecodedOperand operands[ZYDIS_MAX_OPERAND_COUNT] = { };
                if (!ZYAN_SUCCESS(ZydisDecoderDecodeFull(&decoder, code.data() + offset, code.size() - offset,
                                                         &instruction, operands)))
                    throw std::runtime_error("Invalid helper instruction");

                const auto end = offset + instruction.length;
                for (auto byteOffset = offset; byteOffset < end; ++byteOffset)
                {
                    if (occupied[byteOffset])
                        throw std::runtime_error("Overlapping helper instructions");
                    occupied[byteOffset] = true;
                }

                instructionStarts[offset] = true;
                maximumEnd = std::max(maximumEnd, end);
                for (std::uint8_t operandIndex = 0; operandIndex < instruction.operand_count; ++operandIndex)
                    if (operands[operandIndex].type == ZYDIS_OPERAND_TYPE_MEMORY &&
                        (operands[operandIndex].mem.base == ZYDIS_REGISTER_RIP ||
                         operands[operandIndex].mem.base == ZYDIS_REGISTER_EIP))
                        throw std::runtime_error("Helper requires instruction-relative data relocation");

                const auto mnemonic = std::string_view(ZydisMnemonicGetString(instruction.mnemonic));
                if (mnemonic.starts_with("xsave") || mnemonic.starts_with("fxsave") || mnemonic == "fnstenv" ||
                    mnemonic == "fnsave")
                    throw std::runtime_error("Helper exposes instruction-address processor state");

                if (instruction.meta.category == ZYDIS_CATEGORY_CALL ||
                    instruction.meta.category == ZYDIS_CATEGORY_SYSCALL ||
                    instruction.meta.category == ZYDIS_CATEGORY_SYSRET ||
                    instruction.meta.category == ZYDIS_CATEGORY_INTERRUPT)
                    throw std::runtime_error("Helper requires an external execution transition");

                if (instruction.meta.category == ZYDIS_CATEGORY_RET)
                {
                    if (instruction.mnemonic != ZYDIS_MNEMONIC_RET ||
                        instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_NEAR ||
                        instruction.operand_count_visible != 0)
                        throw std::runtime_error("Helper uses a non-Win64 return");
                    break;
                }

                if (instruction.meta.category == ZYDIS_CATEGORY_COND_BR ||
                    instruction.meta.category == ZYDIS_CATEGORY_UNCOND_BR)
                {
                    if (instruction.operand_count_visible != 1 || operands[0].type != ZYDIS_OPERAND_TYPE_IMMEDIATE ||
                        !operands[0].imm.is_relative)
                        throw std::runtime_error("Helper requires indirect control-flow translation");

                    const auto target = static_cast<std::int64_t>(end) + operands[0].imm.value.s;
                    if (target < 0 || static_cast<std::uint64_t>(target) >= code.size())
                        throw std::runtime_error("Helper branch leaves its code region");

                    pending.push_back(static_cast<std::size_t>(target));
                    if (instruction.meta.category == ZYDIS_CATEGORY_UNCOND_BR)
                        break;
                }

                offset = end;
            }
        }

        if (m_image.RelocationOverlaps(functionAddress, maximumEnd))
            throw std::runtime_error("Helper requires PE base relocation");

        return std::vector<std::byte>(code.begin(), code.begin() + static_cast<std::ptrdiff_t>(maximumEnd));
    }
}
