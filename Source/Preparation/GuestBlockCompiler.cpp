#include <Execuseme/Monitor/EGuestRegister.h>
#include <Execuseme/Monitor/GuestSlotBinding.h>
#include <Execuseme/Monitor/GuestSlotLayout.h>
#include <Execuseme/Preparation/GuestBlockCompiler.h>

#include <Zydis/Zydis.h>

#include <stdexcept>

namespace Execuseme::Preparation
{
    void AddBytes(CompiledGuestBlock& block, std::span<const std::byte> bytes)
    {
        block.m_code.insert(block.m_code.end(), bytes.begin(), bytes.end());
    }

    void AddEncoded(CompiledGuestBlock& block, const ZydisEncoderRequest& request)
    {
        std::byte bytes[ZYDIS_MAX_INSTRUCTION_LENGTH] = { };
        auto size = ZyanUSize(sizeof(bytes));
        if (!ZYAN_SUCCESS(ZydisEncoderEncodeInstruction(&request, bytes, &size)))
            throw std::runtime_error("Guest instruction encoding failed");
        AddBytes(block, std::span(bytes, size));
    }

    void AddRelativeMemory(CompiledGuestBlock& block, ZydisMnemonic mnemonic, ZydisRegister registerOperand,
                           std::uint32_t dataOffset, bool store)
    {
        auto request = ZydisEncoderRequest();
        request.machine_mode = ZYDIS_MACHINE_MODE_LONG_64;
        request.mnemonic = mnemonic;
        request.operand_count = registerOperand == ZYDIS_REGISTER_NONE ? 1 : 2;
        const auto memoryIndex = store || registerOperand == ZYDIS_REGISTER_NONE ? 0 : 1;
        const auto registerIndex = store ? 1 : 0;
        request.operands[memoryIndex].type = ZYDIS_OPERAND_TYPE_MEMORY;
        request.operands[memoryIndex].mem.base = ZYDIS_REGISTER_RIP;
        request.operands[memoryIndex].mem.displacement = 0;
        request.operands[memoryIndex].mem.size =
            registerOperand == ZYDIS_REGISTER_NONE
                ? 8
                : ZydisRegisterGetWidth(ZYDIS_MACHINE_MODE_LONG_64, registerOperand) / 8;
        if (registerOperand != ZYDIS_REGISTER_NONE)
        {
            request.operands[registerIndex].type = ZYDIS_OPERAND_TYPE_REGISTER;
            request.operands[registerIndex].reg.value = registerOperand;
        }

        const auto begin = block.m_code.size();
        AddEncoded(block, request);
        auto decoder = ZydisDecoder();
        ZydisDecoderInit(&decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);
        auto instruction = ZydisDecodedInstruction();
        if (!ZYAN_SUCCESS(ZydisDecoderDecodeInstruction(&decoder, nullptr, block.m_code.data() + begin,
                                                        block.m_code.size() - begin, &instruction)) ||
            instruction.raw.disp.size != 32)
            throw std::runtime_error("Invalid generated guest data reference");

        auto fixup = Monitor::GuestCodeFixup();
        fixup.m_codeOffset = static_cast<std::uint32_t>(begin + instruction.raw.disp.offset);
        fixup.m_dataOffset = dataOffset;
        fixup.m_nextInstructionOffset = static_cast<std::uint32_t>(block.m_code.size());
        block.m_fixups.push_back(fixup);
    }

    ZydisRegister SelectScratch(const ZydisDecodedInstruction& instruction, const ZydisDecodedOperand* operands)
    {
        bool used[16] = { };
        used[static_cast<std::size_t>(Monitor::EGuestRegister::RSP)] = true;
        const auto mark = [&used](ZydisRegister value)
        {
            const auto enclosing = ZydisRegisterGetLargestEnclosing(ZYDIS_MACHINE_MODE_LONG_64, value);
            if (ZydisRegisterGetClass(enclosing) == ZYDIS_REGCLASS_GPR64)
            {
                const auto index = ZydisRegisterGetId(enclosing);
                if (index >= 0)
                    used[static_cast<std::size_t>(index)] = true;
            }
        };
        for (std::uint8_t operandIndex = 0; operandIndex < instruction.operand_count; ++operandIndex)
        {
            const auto& operand = operands[operandIndex];
            if (operand.type == ZYDIS_OPERAND_TYPE_REGISTER)
                mark(operand.reg.value);
            else if (operand.type == ZYDIS_OPERAND_TYPE_MEMORY)
            {
                mark(operand.mem.base);
                mark(operand.mem.index);
            }
        }

        const unsigned candidates[] = { 3, 6, 7, 5, 2, 1, 0, 11, 10, 9, 8, 12, 13, 14, 15 };
        for (const auto index : candidates)
            if (!used[index])
                return ZydisRegisterEncode(ZYDIS_REGCLASS_GPR64, static_cast<ZyanU8>(index));

        throw std::runtime_error("Guest instruction has no available scratch register");
    }

    std::uint64_t OriginalMemoryTarget(const ZydisDecodedInstruction& instruction, const ZydisDecodedOperand& operand, std::uint64_t address)
    {
        const auto target = address + instruction.length + static_cast<std::uint64_t>(operand.mem.disp.value);
        return operand.mem.base == ZYDIS_REGISTER_EIP ? static_cast<std::uint32_t>(target) : target;
    }

    std::uint32_t AddLiteral(CompiledGuestBlock& block, std::uint64_t value)
    {
        const auto offset = Monitor::GuestSlotLiteralOffset + block.m_literals.size() * sizeof(value);
        block.m_literals.push_back(value);
        return static_cast<std::uint32_t>(offset);
    }

    bool AccessesFloatingPointEnvironment(ZydisMnemonic mnemonic)
    {
        switch (mnemonic)
        {
        case ZYDIS_MNEMONIC_FNSTENV:
        case ZYDIS_MNEMONIC_FNSAVE:
        case ZYDIS_MNEMONIC_FLDENV:
        case ZYDIS_MNEMONIC_FRSTOR:
        case ZYDIS_MNEMONIC_FXRSTOR:
        case ZYDIS_MNEMONIC_FXRSTOR64:
        case ZYDIS_MNEMONIC_FXSAVE:
        case ZYDIS_MNEMONIC_FXSAVE64:
        case ZYDIS_MNEMONIC_XRSTOR:
        case ZYDIS_MNEMONIC_XRSTOR64:
        case ZYDIS_MNEMONIC_XRSTORS:
        case ZYDIS_MNEMONIC_XRSTORS64:
        case ZYDIS_MNEMONIC_XSAVE:
        case ZYDIS_MNEMONIC_XSAVE64:
        case ZYDIS_MNEMONIC_XSAVEC:
        case ZYDIS_MNEMONIC_XSAVEC64:
        case ZYDIS_MNEMONIC_XSAVEOPT:
        case ZYDIS_MNEMONIC_XSAVEOPT64:
        case ZYDIS_MNEMONIC_XSAVES:
        case ZYDIS_MNEMONIC_XSAVES64:
            return true;
        default:
            return false;
        }
    }

    void AddTargetEvaluation(CompiledGuestBlock& block, const ZydisDecodedInstruction& instruction,
                             const ZydisDecodedOperand* operands, std::uint64_t address,
                             Monitor::GuestInstructionMapping& mapping)
    {
        const auto& operand = operands[0];
        if (operand.type == ZYDIS_OPERAND_TYPE_IMMEDIATE && operand.imm.is_relative)
        {
            block.m_nextInstructionPointer =
                address + instruction.length + static_cast<std::uint64_t>(operand.imm.value.s);
            return;
        }
        if (operand.type == ZYDIS_OPERAND_TYPE_REGISTER)
        {
            block.m_indirectTarget = true;
            mapping.m_instructionBegin = static_cast<std::uint32_t>(block.m_code.size());
            AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, operand.reg.value,
                              offsetof(Monitor::GuestSlotBinding, m_nextInstructionPointer), true);
            mapping.m_instructionEnd = static_cast<std::uint32_t>(block.m_code.size());
            return;
        }
        if (operand.type != ZYDIS_OPERAND_TYPE_MEMORY || operand.size != 64)
            throw std::runtime_error("Invalid near guest branch operand");

        block.m_indirectTarget = true;
        const auto scratch = SelectScratch(instruction, operands);
        mapping.m_scratchRegister = ZydisRegisterGetId(scratch);
        AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, scratch,
                          offsetof(Monitor::GuestSlotBinding, m_savedScratchRegister), true);
        auto request = ZydisEncoderRequest();
        request.machine_mode = ZYDIS_MACHINE_MODE_LONG_64;
        request.mnemonic = ZYDIS_MNEMONIC_MOV;
        request.operand_count = 2;
        request.operands[0].type = ZYDIS_OPERAND_TYPE_REGISTER;
        request.operands[0].reg.value = scratch;
        request.operands[1].type = ZYDIS_OPERAND_TYPE_MEMORY;
        request.operands[1].mem.base = operand.mem.base;
        request.operands[1].mem.index = operand.mem.index;
        request.operands[1].mem.scale = operand.mem.scale;
        request.operands[1].mem.displacement = operand.mem.disp.value;
        request.operands[1].mem.size = 8;
        request.prefixes = instruction.attributes & (ZYDIS_ATTRIB_HAS_SEGMENT_FS | ZYDIS_ATTRIB_HAS_SEGMENT_GS);
        if (operand.mem.base == ZYDIS_REGISTER_RIP || operand.mem.base == ZYDIS_REGISTER_EIP)
        {
            AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, scratch,
                              AddLiteral(block, OriginalMemoryTarget(instruction, operand, address)), false);
            request.operands[1].mem.base = scratch;
            request.operands[1].mem.index = ZYDIS_REGISTER_NONE;
            request.operands[1].mem.scale = 0;
            request.operands[1].mem.displacement = 0;
        }
        else
            request.address_size_hint =
                instruction.address_width == 32 ? ZYDIS_ADDRESS_SIZE_HINT_32 : ZYDIS_ADDRESS_SIZE_HINT_64;

        mapping.m_instructionBegin = static_cast<std::uint32_t>(block.m_code.size());
        AddEncoded(block, request);
        mapping.m_instructionEnd = static_cast<std::uint32_t>(block.m_code.size());
        AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, scratch,
                          offsetof(Monitor::GuestSlotBinding, m_nextInstructionPointer), true);
        AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, scratch,
                          offsetof(Monitor::GuestSlotBinding, m_savedScratchRegister), false);
    }

    CompiledGuestBlock GuestBlockCompiler::Compile(std::span<const std::byte> source, std::uint64_t originalAddress, std::size_t maximumCodeBytes) const
    {
        auto decoder = ZydisDecoder();
        ZydisDecoderInit(&decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);
        auto block = CompiledGuestBlock();
        while (block.m_sourceSize < source.size())
        {
            if (block.m_code.size() == maximumCodeBytes && block.m_sourceSize != 0)
                break;

            const auto offset = block.m_sourceSize;
            auto instruction = ZydisDecodedInstruction();
            ZydisDecodedOperand operands[ZYDIS_MAX_OPERAND_COUNT] = { };
            if (!ZYAN_SUCCESS(ZydisDecoderDecodeFull(&decoder, source.data() + offset, source.size() - offset,
                                                     &instruction, operands)))
                throw std::runtime_error("Invalid guest instruction");

            if (AccessesFloatingPointEnvironment(instruction.mnemonic))
                throw std::runtime_error("Guest x87 environment translation is required");

            if (instruction.meta.category == ZYDIS_CATEGORY_RET &&
                (instruction.mnemonic != ZYDIS_MNEMONIC_RET || instruction.meta.branch_type != ZYDIS_BRANCH_TYPE_NEAR ||
                 instruction.operand_width != 64))
                throw std::runtime_error("Unsupported guest return transition");

            const auto savedCode = block.m_code.size();
            const auto savedFixups = block.m_fixups.size();
            const auto savedLiterals = block.m_literals.size();
            auto mapping = Monitor::GuestInstructionMapping();
            mapping.m_originalInstructionPointer = originalAddress + offset;
            mapping.m_originalSize = instruction.length;
            mapping.m_fragmentBegin = static_cast<std::uint32_t>(savedCode);
            mapping.m_instructionBegin = mapping.m_fragmentBegin;
            mapping.m_instructionEnd = mapping.m_fragmentBegin;
            block.m_nextInstructionPointer = originalAddress + offset + instruction.length;
            bool terminal = false;

            if (instruction.meta.category == ZYDIS_CATEGORY_CALL ||
                instruction.meta.category == ZYDIS_CATEGORY_UNCOND_BR)
            {
                AddTargetEvaluation(block, instruction, operands, originalAddress + offset, mapping);
                block.m_controlFlow = instruction.meta.category == ZYDIS_CATEGORY_CALL
                                          ? Monitor::EGuestControlFlow::CALL
                                          : Monitor::EGuestControlFlow::JUMP;
                if (block.m_controlFlow == Monitor::EGuestControlFlow::CALL)
                    block.m_returnInstructionPointer = originalAddress + offset + instruction.length;
                terminal = true;
            }
            else if (instruction.meta.category == ZYDIS_CATEGORY_RET && instruction.mnemonic == ZYDIS_MNEMONIC_RET &&
                     instruction.meta.branch_type == ZYDIS_BRANCH_TYPE_NEAR)
            {
                const auto scratch = ZYDIS_REGISTER_RAX;
                mapping.m_scratchRegister = 0;
                AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, scratch,
                                  offsetof(Monitor::GuestSlotBinding, m_savedScratchRegister), true);
                const unsigned char loadReturn[] = { 0x48, 0x8b, 0x04, 0x24 };
                mapping.m_instructionBegin = static_cast<std::uint32_t>(block.m_code.size());
                AddBytes(block, std::as_bytes(std::span(loadReturn)));
                mapping.m_instructionEnd = static_cast<std::uint32_t>(block.m_code.size());
                AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, scratch,
                                  offsetof(Monitor::GuestSlotBinding, m_nextInstructionPointer), true);
                AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, scratch,
                                  offsetof(Monitor::GuestSlotBinding, m_savedScratchRegister), false);
                block.m_controlFlow = Monitor::EGuestControlFlow::RETURN;
                block.m_returnStackAdjustment =
                    8 +
                    (instruction.operand_count_visible == 0 ? 0 : static_cast<std::uint32_t>(operands[0].imm.value.u));
                terminal = true;
            }
            else if (instruction.meta.category == ZYDIS_CATEGORY_COND_BR)
            {
                if (operands[0].type != ZYDIS_OPERAND_TYPE_IMMEDIATE || !operands[0].imm.is_relative)
                    throw std::runtime_error("Invalid guest conditional branch");
                block.m_takenInstructionPointer =
                    originalAddress + offset + instruction.length + static_cast<std::uint64_t>(operands[0].imm.value.s);
                if ((instruction.opcode_map == ZYDIS_OPCODE_MAP_DEFAULT && instruction.opcode >= 0x70 &&
                     instruction.opcode <= 0x7f) ||
                    (instruction.opcode_map == ZYDIS_OPCODE_MAP_0F && instruction.opcode >= 0x80 &&
                     instruction.opcode <= 0x8f))
                {
                    const unsigned char conditional[] = {
                        0x0f, static_cast<unsigned char>(0x90 | (instruction.opcode & 15)), 0x05, 0, 0, 0, 0
                    };
                    AddBytes(block, std::as_bytes(std::span(conditional)));
                    auto fixup = Monitor::GuestCodeFixup();
                    fixup.m_codeOffset = static_cast<std::uint32_t>(block.m_code.size() - 4);
                    fixup.m_dataOffset = offsetof(Monitor::GuestSlotBinding, m_branchTaken);
                    fixup.m_nextInstructionOffset = static_cast<std::uint32_t>(block.m_code.size());
                    block.m_fixups.push_back(fixup);
                }
                else if (instruction.mnemonic == ZYDIS_MNEMONIC_LOOP || instruction.mnemonic == ZYDIS_MNEMONIC_LOOPE ||
                         instruction.mnemonic == ZYDIS_MNEMONIC_LOOPNE ||
                         instruction.mnemonic == ZYDIS_MNEMONIC_JRCXZ || instruction.mnemonic == ZYDIS_MNEMONIC_JECXZ)
                {
                    auto branch =
                        std::vector<std::byte>(source.begin() + offset, source.begin() + offset + instruction.length);
                    branch[instruction.raw.imm[0].offset] = std::byte(2);
                    AddBytes(block, branch);
                    const unsigned char skip[] = { 0xeb, 7 };
                    AddBytes(block, std::as_bytes(std::span(skip)));
                    const unsigned char taken[] = { 0xc6, 0x05, 0, 0, 0, 0, 1 };
                    AddBytes(block, std::as_bytes(std::span(taken)));
                    auto fixup = Monitor::GuestCodeFixup();
                    fixup.m_codeOffset = static_cast<std::uint32_t>(block.m_code.size() - 5);
                    fixup.m_dataOffset = offsetof(Monitor::GuestSlotBinding, m_branchTaken);
                    fixup.m_nextInstructionOffset = static_cast<std::uint32_t>(block.m_code.size());
                    block.m_fixups.push_back(fixup);
                }
                else
                    throw std::runtime_error("Unsupported guest conditional control transfer");
                block.m_controlFlow = Monitor::EGuestControlFlow::CONDITIONAL_JUMP;
                terminal = true;
            }
            else
            {
                std::uint8_t relativeOperand = instruction.operand_count;
                for (std::uint8_t operandIndex = 0; operandIndex < instruction.operand_count; ++operandIndex)
                    if (operands[operandIndex].type == ZYDIS_OPERAND_TYPE_MEMORY &&
                        (operands[operandIndex].mem.base == ZYDIS_REGISTER_RIP ||
                         operands[operandIndex].mem.base == ZYDIS_REGISTER_EIP))
                        relativeOperand = operandIndex;

                if (relativeOperand != instruction.operand_count)
                {
                    const auto target =
                        OriginalMemoryTarget(instruction, operands[relativeOperand], originalAddress + offset);
                    if (instruction.mnemonic == ZYDIS_MNEMONIC_LEA)
                    {
                        AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, operands[0].reg.value, AddLiteral(block, target),
                                          false);
                        mapping.m_instructionEnd = static_cast<std::uint32_t>(block.m_code.size());
                    }
                    else
                    {
                        const auto scratch = SelectScratch(instruction, operands);
                        mapping.m_scratchRegister = ZydisRegisterGetId(scratch);
                        AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, scratch,
                                          offsetof(Monitor::GuestSlotBinding, m_savedScratchRegister), true);
                        AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, scratch, AddLiteral(block, target), false);
                        auto request = ZydisEncoderRequest();
                        if (!ZYAN_SUCCESS(ZydisEncoderDecodedInstructionToEncoderRequest(
                                &instruction, operands, instruction.operand_count_visible, &request)))
                            throw std::runtime_error("Guest instruction conversion failed");
                        request.operands[relativeOperand].mem.base = scratch;
                        request.operands[relativeOperand].mem.displacement = 0;
                        request.address_size_hint = ZYDIS_ADDRESS_SIZE_HINT_64;
                        mapping.m_instructionBegin = static_cast<std::uint32_t>(block.m_code.size());
                        AddEncoded(block, request);
                        mapping.m_instructionEnd = static_cast<std::uint32_t>(block.m_code.size());
                        AddRelativeMemory(block, ZYDIS_MNEMONIC_MOV, scratch,
                                          offsetof(Monitor::GuestSlotBinding, m_savedScratchRegister), false);
                    }
                }
                else
                {
                    AddBytes(block, source.subspan(offset, instruction.length));
                    mapping.m_instructionEnd = static_cast<std::uint32_t>(block.m_code.size());
                }
                if (instruction.mnemonic == ZYDIS_MNEMONIC_SYSCALL)
                {
                    block.m_controlFlow = Monitor::EGuestControlFlow::SYSTEM_CALL;
                    terminal = true;
                }
            }

            if (block.m_code.size() > maximumCodeBytes)
            {
                block.m_code.resize(savedCode);
                block.m_fixups.resize(savedFixups);
                block.m_literals.resize(savedLiterals);
                block.m_controlFlow = Monitor::EGuestControlFlow::FALLTHROUGH;
                block.m_takenInstructionPointer = 0;
                block.m_returnInstructionPointer = 0;
                block.m_returnStackAdjustment = 0;
                block.m_indirectTarget = false;
                block.m_nextInstructionPointer = originalAddress + offset;
                if (offset == 0)
                    throw std::runtime_error("Guest instruction exceeds fragment capacity");
                break;
            }
            mapping.m_fragmentEnd = static_cast<std::uint32_t>(block.m_code.size());
            block.m_mappings.push_back(mapping);
            block.m_sourceSize += instruction.length;
            if (terminal)
                break;
        }
        if (block.m_sourceSize == 0)
            throw std::runtime_error("Empty guest code region");
        return block;
    }
}
