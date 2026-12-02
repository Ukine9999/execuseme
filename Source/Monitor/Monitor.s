.intel_syntax noprefix
.text
.globl MonitorEntry
.p2align 4
.seh_proc MonitorEntry
MonitorEntry:
    push rbx
    .seh_pushreg rbx
    push rbp
    .seh_pushreg rbp
    push rsi
    .seh_pushreg rsi
    push rdi
    .seh_pushreg rdi
    push r12
    .seh_pushreg r12
    push r13
    .seh_pushreg r13
    push r14
    .seh_pushreg r14
    push r15
    .seh_pushreg r15
    sub rsp, 40
    .seh_stackalloc 40
    .seh_endprologue
    mov rbx, rcx
    mov r12, rdx
    xor r15d, r15d
    cld
NextFragment:
    mov rax, qword ptr [r12]
    cmp rax, -1
    je Completed
    cmp rax, qword ptr [rbx + 24]
    jae InvalidIndex
    lea r13, [rax + rax * 2]
    shl r13, 3
    add r13, qword ptr [rbx + 16]
    mov rbp, qword ptr [r13 + 8]
    test rbp, rbp
    je InvalidSize
    xor r10d, r10d
CapacitySearch:
    cmp r10, qword ptr [rbx + 8]
    jae InsufficientCapacity
    lea rax, [r10 + r10 * 2]
    shl rax, 4
    add rax, qword ptr [rbx]
    cmp rbp, qword ptr [rax + 8]
    jbe AcquireSlot
    inc r10
    jmp CapacitySearch
AcquireSlot:
    cmp r15, qword ptr [rbx + 8]
    jb SlotIndexReady
    xor r15d, r15d
SlotIndexReady:
    lea r14, [r15 + r15 * 2]
    shl r14, 4
    add r14, qword ptr [rbx]
    inc r15
    cmp rbp, qword ptr [r14 + 8]
    ja AcquireSlot
    xor eax, eax
    mov ecx, 1
    lock cmpxchg dword ptr [r14 + 40], ecx
    je SlotAcquired
    pause
    jmp AcquireSlot
SlotAcquired:
    mov rsi, qword ptr [r13]
    cmp rsi, qword ptr [r14 + 16]
    jne CopyFragment
    mov rax, qword ptr [r13 + 16]
    cmp rax, qword ptr [r14 + 24]
    jne CopyFragment
    cmp rbp, qword ptr [r14 + 32]
    je InvokeFragment
CopyFragment:
    mov rdi, qword ptr [r14]
    mov rcx, rbp
    rep movsb
    mov rcx, qword ptr [rbx + 40]
    mov rdx, qword ptr [r14]
    mov r8, rbp
    call qword ptr [rbx + 32]
    test eax, eax
    je FlushFailed
    mov rax, qword ptr [r13]
    mov qword ptr [r14 + 16], rax
    mov rax, qword ptr [r13 + 16]
    mov qword ptr [r14 + 24], rax
    mov qword ptr [r14 + 32], rbp
    inc qword ptr [r12 + 24]
InvokeFragment:
    mov rcx, qword ptr [r12 + 8]
    call qword ptr [r14]
    mov qword ptr [r12], rax
    inc qword ptr [r12 + 16]
    mov dword ptr [r14 + 40], 0
    jmp NextFragment
FlushFailed:
    mov qword ptr [r14 + 16], 0
    mov dword ptr [r14 + 40], 0
    mov eax, 4
    jmp ReturnToCaller
InvalidIndex:
    mov eax, 1
    jmp ReturnToCaller
InvalidSize:
    mov eax, 2
    jmp ReturnToCaller
InsufficientCapacity:
    mov eax, 3
    jmp ReturnToCaller
Completed:
    xor eax, eax
ReturnToCaller:
    add rsp, 40
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    ret
.seh_endproc

.globl InvokeGuest
.globl CaptureGuestExit
.p2align 4
.seh_proc InvokeGuest
InvokeGuest:
    push rbx
    .seh_pushreg rbx
    push rbp
    .seh_pushreg rbp
    push rsi
    .seh_pushreg rsi
    push rdi
    .seh_pushreg rdi
    push r12
    .seh_pushreg r12
    push r13
    .seh_pushreg r13
    push r14
    .seh_pushreg r14
    push r15
    .seh_pushreg r15
    sub rsp, 40
    .seh_stackalloc 40
    .seh_endprologue
    mov rbx, rcx
    mov qword ptr [rbx + 160], rsp
    mov rdi, qword ptr [rbx + 144]
    fxsave64 [rdi]
    call qword ptr [rbx + 216]
    mov dword ptr [rbx + 236], eax
    mov ecx, dword ptr [rbx + 232]
    call qword ptr [rbx + 224]
    mov rdi, qword ptr [rbx + 152]
    cmp dword ptr [rbx + 192], 0
    je RestoreGuestLegacyState
    mov eax, dword ptr [rbx + 184]
    mov edx, dword ptr [rbx + 188]
    xrstor64 [rdi]
    jmp RestoreGuestRegisters
RestoreGuestLegacyState:
    fxrstor64 [rdi]
RestoreGuestRegisters:
    mov rax, rbx
    mov rcx, qword ptr [rax + 136]
    push rcx
    popfq
    mov rcx, qword ptr [rax + 8]
    mov rdx, qword ptr [rax + 16]
    mov rbx, qword ptr [rax + 24]
    mov rbp, qword ptr [rax + 40]
    mov rsi, qword ptr [rax + 48]
    mov rdi, qword ptr [rax + 56]
    mov r8, qword ptr [rax + 64]
    mov r9, qword ptr [rax + 72]
    mov r10, qword ptr [rax + 80]
    mov r11, qword ptr [rax + 88]
    mov r12, qword ptr [rax + 96]
    mov r13, qword ptr [rax + 104]
    mov r14, qword ptr [rax + 112]
    mov r15, qword ptr [rax + 120]
    mov rsp, qword ptr [rax + 32]
    jmp qword ptr [rax + 176]
CaptureGuestExit:
    mov qword ptr [rax + 24], rbx
CaptureGuestRegisters:
    mov qword ptr [rax + 8], rcx
    mov qword ptr [rax + 16], rdx
    mov qword ptr [rax + 32], rsp
    mov qword ptr [rax + 40], rbp
    mov qword ptr [rax + 48], rsi
    mov qword ptr [rax + 56], rdi
    mov qword ptr [rax + 64], r8
    mov qword ptr [rax + 72], r9
    mov qword ptr [rax + 80], r10
    mov qword ptr [rax + 88], r11
    mov qword ptr [rax + 96], r12
    mov qword ptr [rax + 104], r13
    mov qword ptr [rax + 112], r14
    mov qword ptr [rax + 120], r15
    mov rsp, qword ptr [rax + 160]
    pushfq
    pop qword ptr [rax + 136]
    cld
    mov rbx, rax
    cmp qword ptr [rbx + 200], 0
    je CaptureTranslatedGuestExit
    mov rax, qword ptr [rbx + 208]
    mov qword ptr [rbx + 128], rax
    mov qword ptr [rbx + 200], 0
    jmp SaveGuestExtendedState
CaptureTranslatedGuestExit:
    mov rsi, qword ptr [rbx + 168]
    mov rax, qword ptr [rsi + 8]
    mov qword ptr [rbx], rax
    mov rax, qword ptr [rsi + 16]
    cmp byte ptr [rsi + 32], 0
    je GuestInstructionPointerReady
    mov rax, qword ptr [rsi + 24]
GuestInstructionPointerReady:
    mov qword ptr [rbx + 128], rax
SaveGuestExtendedState:
    mov rdi, qword ptr [rbx + 152]
    cmp dword ptr [rbx + 192], 0
    je SaveGuestLegacyState
    mov eax, dword ptr [rbx + 184]
    mov edx, dword ptr [rbx + 188]
    xsave64 [rdi]
    jmp RestoreHostFloatingPointState
SaveGuestLegacyState:
    fxsave64 [rdi]
RestoreHostFloatingPointState:
    call qword ptr [rbx + 216]
    mov dword ptr [rbx + 232], eax
    mov ecx, dword ptr [rbx + 236]
    call qword ptr [rbx + 224]
    mov rdi, qword ptr [rbx + 144]
    fxrstor64 [rdi]
    xor eax, eax
    add rsp, 40
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    ret
.globl NativeCallStub
NativeCallStub:
    mov rbx, rax
    mov rax, qword ptr [rbx]
    lea rsp, [rsp + 8]
    call qword ptr [rbx + 200]
    mov qword ptr [rbx], rax
    mov qword ptr [rbx + 8], rcx
    mov rcx, qword ptr [rbx + 208]
    mov qword ptr [rsp - 8], rcx
    mov rcx, qword ptr [rbx + 8]
    mov rax, rbx
    jmp CaptureGuestRegisters
.seh_endproc

.globl RunGuestProgram
.p2align 4
.seh_proc RunGuestProgram
RunGuestProgram:
    push rbx
    .seh_pushreg rbx
    push rbp
    .seh_pushreg rbp
    push rsi
    .seh_pushreg rsi
    push rdi
    .seh_pushreg rdi
    push r12
    .seh_pushreg r12
    push r13
    .seh_pushreg r13
    push r14
    .seh_pushreg r14
    push r15
    .seh_pushreg r15
    sub rsp, 56
    .seh_stackalloc 56
    .seh_endprologue
    mov rbx, rcx
    mov r12, qword ptr [rbx + 48]
    mov qword ptr [rsp + 32], 0
    mov rax, qword ptr [rbx + 88]
    mov qword ptr [rsp + 40], rax
GuestDispatch:
    mov r13, qword ptr [rbx + 112]
    test r13, r13
    je GuestDispatchReady
    cmp dword ptr [r13], 0
    je GuestDispatchReady
    call qword ptr [r12 + 216]
    mov dword ptr [rsp + 52], eax
GuestPauseCheck:
    mov eax, dword ptr [r13]
    test al, 0x7f
    jz GuestPauseClear
    test eax, 0x100
    jnz GuestPauseWait
    mov qword ptr [r13 + 8], r12
    mov edx, eax
    or edx, 0x100
    lock cmpxchg dword ptr [r13], edx
    jne GuestPauseCheck
    mov rcx, r13
    call qword ptr [r13 + 24]
    jmp GuestPauseCheck
GuestPauseWait:
    mov dword ptr [rsp + 48], eax
    mov rcx, r13
    lea rdx, [rsp + 48]
    mov r8d, 4
    mov r9d, -1
    call qword ptr [r13 + 16]
    jmp GuestPauseCheck
GuestPauseClear:
    xor edx, edx
    lock cmpxchg dword ptr [r13], edx
    jne GuestPauseCheck
    mov ecx, dword ptr [rsp + 52]
    call qword ptr [r12 + 224]
GuestDispatchReady:
    mov rdx, qword ptr [r12 + 128]
    cmp rdx, qword ptr [rbx + 56]
    je GuestProgramComplete
    xor r8d, r8d
    mov r9, qword ptr [rbx + 24]
GuestFragmentSearch:
    cmp r8, r9
    jae GuestUnknownTarget
    mov rax, r9
    sub rax, r8
    shr rax, 1
    add rax, r8
    imul r13, rax, 88
    add r13, qword ptr [rbx + 16]
    cmp rdx, qword ptr [r13 + 72]
    je GuestFragmentFound
    jb GuestSearchLower
    lea r8, [rax + 1]
    jmp GuestFragmentSearch
GuestSearchLower:
    mov r9, rax
    jmp GuestFragmentSearch
GuestFragmentFound:
    cmp byte ptr [r13 + 80], 4
    ja GuestInvalidFragment
    mov rax, qword ptr [rbx + 80]
    cmp rax, 128
    jb GuestInvalidFragment
    sub rax, 128
    shr rax, 3
    cmp qword ptr [r13 + 40], rax
    ja GuestInvalidFragment
    xor r10d, r10d
GuestCapacitySearch:
    cmp r10, qword ptr [rbx + 8]
    jae GuestInsufficientCapacity
    imul rax, r10, 48
    add rax, qword ptr [rbx]
    mov rcx, qword ptr [rax + 8]
    cmp rcx, 69
    jb GuestCapacityNext
    sub rcx, 69
    cmp qword ptr [r13 + 8], rcx
    jbe GuestAcquireSlot
GuestCapacityNext:
    inc r10
    jmp GuestCapacitySearch
GuestAcquireSlot:
    mov rbp, qword ptr [rsp + 32]
    cmp rbp, qword ptr [rbx + 8]
    jb GuestSlotIndexReady
    xor ebp, ebp
GuestSlotIndexReady:
    lea rax, [rbp + 1]
    mov qword ptr [rsp + 32], rax
    imul r14, rbp, 48
    add r14, qword ptr [rbx]
    mov rcx, qword ptr [r14 + 8]
    cmp rcx, 69
    jb GuestAcquireSlot
    sub rcx, 69
    cmp qword ptr [r13 + 8], rcx
    ja GuestAcquireSlot
    xor eax, eax
    mov ecx, 1
    lock cmpxchg dword ptr [r14 + 40], ecx
    je GuestSlotAcquired
    pause
    jmp GuestAcquireSlot
GuestSlotAcquired:
    mov qword ptr [r14 + 16], 0
    mov r15, rbp
    imul r15, qword ptr [rbx + 72]
    add r15, qword ptr [rbx + 64]
    mov qword ptr [r15], r12
    mov rax, qword ptr [r13 + 48]
    mov qword ptr [r15 + 16], rax
    mov rax, qword ptr [r13 + 56]
    mov qword ptr [r15 + 24], rax
    mov qword ptr [r15 + 32], 0
    lea rax, [rip + CaptureGuestExit]
    mov qword ptr [r15 + 40], rax
    mov rax, qword ptr [r13 + 64]
    mov qword ptr [r15 + 48], rax
    mov qword ptr [r12 + 168], r15
    mov rdi, qword ptr [r14]
    mov qword ptr [r12 + 176], rdi
    lea rsi, [rip + GuestSlotStubBytes]
    mov ecx, 36
    cld
    rep movsb
    mov rdi, qword ptr [r14]
    lea rax, [r15 + 8]
    lea rdx, [rdi + 23]
    sub rax, rdx
    mov dword ptr [rdi + 19], eax
    mov rax, r15
    lea rdx, [rdi + 30]
    sub rax, rdx
    mov dword ptr [rdi + 26], eax
    lea rax, [r15 + 40]
    lea rdx, [rdi + 36]
    sub rax, rdx
    mov dword ptr [rdi + 32], eax
    add rdi, 64
    mov rsi, qword ptr [r13]
    mov rcx, qword ptr [r13 + 8]
    rep movsb
    mov byte ptr [rdi], 0xe9
    mov rax, qword ptr [r14]
    add rax, 16
    lea rdx, [rdi + 5]
    sub rax, rdx
    mov dword ptr [rdi + 1], eax
    lea rdi, [r15 + 128]
    mov rsi, qword ptr [r13 + 32]
    mov rcx, qword ptr [r13 + 40]
    rep movsq
    mov rsi, qword ptr [r13 + 16]
    mov rcx, qword ptr [r13 + 24]
    mov rdi, qword ptr [r14]
    add rdi, 64
GuestApplyFixup:
    test rcx, rcx
    je GuestPublishFragment
    mov eax, dword ptr [rsi]
    add rax, 4
    cmp rax, qword ptr [r13 + 8]
    ja GuestInvalidLeasedFragment
    mov edx, dword ptr [rsi + 8]
    cmp rdx, qword ptr [r13 + 8]
    ja GuestInvalidLeasedFragment
    mov eax, dword ptr [rsi + 4]
    cmp rax, qword ptr [rbx + 80]
    jae GuestInvalidLeasedFragment
    add rax, r15
    add rdx, rdi
    sub rax, rdx
    mov edx, dword ptr [rsi]
    mov dword ptr [rdi + rdx], eax
    add rsi, 12
    dec rcx
    jmp GuestApplyFixup
GuestPublishFragment:
    mov rcx, qword ptr [rbx + 40]
    mov rdx, qword ptr [r14]
    mov r8, qword ptr [r13 + 8]
    add r8, 69
    call qword ptr [rbx + 32]
    test eax, eax
    je GuestFlushFailed
    mov rcx, r12
    call InvokeGuest
    mov dword ptr [r14 + 40], 0
    cmp byte ptr [r13 + 80], 3
    je GuestCommitCall
    cmp byte ptr [r13 + 80], 4
    jne GuestFinishTransition
    mov eax, dword ptr [r13 + 84]
    add qword ptr [r12 + 32], rax
    jmp GuestFinishTransition
GuestCommitCall:
    mov rax, qword ptr [r12 + 32]
    mov rdx, qword ptr [r13 + 64]
    mov qword ptr [rax - 8], rdx
    sub rax, 8
    mov qword ptr [r12 + 32], rax
GuestFinishTransition:
    cmp qword ptr [rbx + 88], 0
    je GuestDispatch
    dec qword ptr [rsp + 40]
    jne GuestDispatch
    jmp GuestProgramComplete
GuestInvalidLeasedFragment:
    mov dword ptr [r14 + 40], 0
GuestInvalidFragment:
    mov eax, 2
    jmp GuestProgramReturn
GuestFlushFailed:
    mov dword ptr [r14 + 40], 0
    mov eax, 4
    jmp GuestProgramReturn
GuestInsufficientCapacity:
    mov eax, 3
    jmp GuestProgramReturn
GuestUnknownTarget:
    xor r8d, r8d
    mov r9, qword ptr [rbx + 104]
GuestNativeTargetSearch:
    cmp r8, r9
    jae GuestMissingTarget
    mov rax, r9
    sub rax, r8
    shr rax, 1
    add rax, r8
    mov rcx, qword ptr [rbx + 96]
    cmp rdx, qword ptr [rcx + rax * 8]
    je GuestInvokeNativeTarget
    jb GuestNativeSearchLower
    lea r8, [rax + 1]
    jmp GuestNativeTargetSearch
GuestNativeSearchLower:
    mov r9, rax
    jmp GuestNativeTargetSearch
GuestInvokeNativeTarget:
    mov qword ptr [r12 + 200], rdx
    mov rax, qword ptr [r12 + 32]
    mov rax, qword ptr [rax]
    mov qword ptr [r12 + 208], rax
    lea rax, [rip + NativeCallStub]
    mov qword ptr [r12 + 176], rax
    mov rcx, r12
    call InvokeGuest
    jmp GuestFinishTransition
GuestMissingTarget:
    mov eax, 1
    jmp GuestProgramReturn
GuestProgramComplete:
    xor eax, eax
GuestProgramReturn:
    add rsp, 56
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    ret
.seh_endproc
GuestSlotStubBytes:
    .byte 0x48, 0x8b, 0, 0xe9, 56, 0, 0, 0
    .quad 0
    .byte 0x48, 0x89, 0x05, 0, 0, 0, 0
    .byte 0x48, 0x8b, 0x05, 0, 0, 0, 0
    .byte 0xff, 0x25, 0, 0, 0, 0

.globl RunGuestCallback
.p2align 4
.seh_proc RunGuestCallback
RunGuestCallback:
    push rbp
    .seh_pushreg rbp
    push rbx
    .seh_pushreg rbx
    push rsi
    .seh_pushreg rsi
    push rdi
    .seh_pushreg rdi
    sub rsp, 72
    .seh_stackalloc 72
    mov rbp, rsp
    .seh_setframe rbp, 0
    .seh_endprologue
    mov rbx, rcx
    mov qword ptr [rbp + 32], rdx
    mov qword ptr [rbp + 40], r8
    mov qword ptr [rbp + 48], r9
    mov eax, dword ptr [rbx + 48]
    cmp eax, 512
    jb CallbackFailure
    mov ecx, dword ptr [rbx + 52]
    cmp ecx, 4096
    jb CallbackFailure
    lea rdx, [rax + rcx + 1024]
    mov rax, rbp
    sub rax, rdx
    and rax, -64
    mov rdx, rbp
CallbackProbeStack:
    sub rdx, 4096
    cmp rdx, rax
    jbe CallbackStackReady
    test byte ptr [rdx], 0
    jmp CallbackProbeStack
CallbackStackReady:
    test byte ptr [rax], 0
    mov rsp, rax
    lea rdi, [rsp + 64]
    mov ecx, dword ptr [rbx + 48]
    add ecx, 896
    xor eax, eax
    cld
    rep stosb

    lea rsi, [rsp + 64]
    lea rax, [rsp + 448]
    mov qword ptr [rsi + 144], rax
    lea rdi, [rsp + 960]
    mov qword ptr [rsi + 152], rdi
    mov rax, qword ptr [rbx + 24]
    mov qword ptr [rsi + 184], rax
    test rax, rax
    je CallbackSaveLegacyState
    mov dword ptr [rsi + 192], 1
    mov rdx, rax
    shr rdx, 32
    xsave64 [rdi]
    jmp CallbackStateReady
CallbackSaveLegacyState:
    fxsave64 [rdi]
CallbackStateReady:
    mov rax, qword ptr [rbx + 8]
    mov qword ptr [rsi + 128], rax
    mov rax, qword ptr [rbx + 16]
    mov qword ptr [rsi + 8], rax
    mov rax, qword ptr [rbp + 32]
    mov qword ptr [rsi + 16], rax
    mov rax, qword ptr [rbp + 40]
    mov qword ptr [rsi + 64], rax
    mov rax, qword ptr [rbp + 48]
    mov qword ptr [rsi + 72], rax
    mov qword ptr [rsi + 136], 0x202
    lea rax, [rbp - 40]
    mov qword ptr [rsi + 32], rax
    mov rdx, qword ptr [rbp + 104]
    mov qword ptr [rax], rdx
    mov rax, qword ptr [rbx + 32]
    mov qword ptr [rsi + 216], rax
    mov rax, qword ptr [rbx + 40]
    mov qword ptr [rsi + 224], rax
    call qword ptr [rbx + 32]
    mov dword ptr [rsi + 232], eax

    lea rdi, [rsp + 304]
    mov rsi, qword ptr [rbx]
    mov ecx, 15
    rep movsq
    lea rsi, [rsp + 64]
    lea rcx, [rsp + 304]
    mov qword ptr [rcx + 48], rsi
    mov rax, qword ptr [rbp + 104]
    mov qword ptr [rcx + 56], rax
    call RunGuestProgram
    test eax, eax
    jne CallbackFailure
    mov ecx, dword ptr [rsi + 232]
    call qword ptr [rbx + 40]
    mov eax, dword ptr [rsi]
    jmp CallbackReturn
CallbackFailure:
    mov eax, dword ptr [rbx + 56]
CallbackReturn:
    lea rsp, [rbp + 72]
    pop rdi
    pop rsi
    pop rbx
    pop rbp
    ret
.seh_endproc
