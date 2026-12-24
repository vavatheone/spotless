.intel_syntax noprefix
.section .entry,"ax",@progbits
.global spotless_http_filter
.type spotless_http_filter,@function
spotless_http_filter:
    sub rsp, 8
    mov rdi, rbx
    call spotless_filter_decide
    test eax, eax
    jne blocked
    add rsp, 8
    /* Recreate the formatter's register arguments; stack arguments are intact. */
    mov rdi, qword ptr [rbx + 0x08]
    mov rsi, qword ptr [rbx + 0x10]
    movzx edx, byte ptr [rbx + 0x160]
    lea rcx, [rbx + 0xd8]
    mov r8d, dword ptr [rbx + 0x158]
    mov r9d, dword ptr [rbx + 0x15c]
    movabs rax, 0x4a0450
    jmp rax
blocked:
    add rsp, 8
    mov eax, -1
    ret
.size spotless_http_filter, .-spotless_http_filter

/* The installer resolves these markers in the target process before staging. */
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
