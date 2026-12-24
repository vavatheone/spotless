.intel_syntax noprefix
.section .entry,"ax",@progbits
.global spotless_http_result_entry
.type spotless_http_result_entry,@function
spotless_http_result_entry:
    test rdi, rdi
    je null_context
    mov eax, dword ptr [rdi]
    push rax
    push rdi
    push rsi
    push rdx
    push rcx
    push r8
    push r9
    push r10
    push r11
    sub rsp, 128
    movdqu [rsp + 0], xmm0
    movdqu [rsp + 16], xmm1
    movdqu [rsp + 32], xmm2
    movdqu [rsp + 48], xmm3
    movdqu [rsp + 64], xmm4
    movdqu [rsp + 80], xmm5
    movdqu [rsp + 96], xmm6
    movdqu [rsp + 112], xmm7
    mov esi, dword ptr [rsp + 192]
    call spotless_http_result_hit
    movdqu xmm0, [rsp + 0]
    movdqu xmm1, [rsp + 16]
    movdqu xmm2, [rsp + 32]
    movdqu xmm3, [rsp + 48]
    movdqu xmm4, [rsp + 64]
    movdqu xmm5, [rsp + 80]
    movdqu xmm6, [rsp + 96]
    movdqu xmm7, [rsp + 112]
    add rsp, 128
    pop r11
    pop r10
    pop r9
    pop r8
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    pop rax
    test rdi, rdi
    ret
null_context:
    movabs r11, 0x4a2608
    jmp r11
.size spotless_http_result_entry, .-spotless_http_result_entry
.section .slots,"a",@progbits
.balign 8
.global spotless_trace_open, spotless_trace_write, spotless_trace_close
.global spotless_trace_seek, spotless_trace_errno
spotless_trace_open:  .quad 0x4e45504f544f5053
spotless_trace_write: .quad 0x45544952544f5053
spotless_trace_close: .quad 0x45534f4c43544f50
spotless_trace_seek:  .quad 0x4b454553544f5053
spotless_trace_errno: .quad 0x4f4e5252544f5053
.section .note.GNU-stack,"",@progbits
