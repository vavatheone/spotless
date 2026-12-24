.intel_syntax noprefix
.text
.global invoke_status
.type invoke_status,@function
invoke_status:
    push rbx
    mov rbx, rdi
    mov rdi, rsi
    mov rsi, rdx
    mov rdx, rcx
    mov rcx, r8
    call spotless_http_status_entry
    pop rbx
    ret
.section .note.GNU-stack,"",@progbits
