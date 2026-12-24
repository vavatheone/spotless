.intel_syntax noprefix
.text
.global invoke_ad_media
.type invoke_ad_media,@function
invoke_ad_media:
    push rbx
    mov rbx, rdi
    mov rdi, rsi
    mov rsi, rdx
    mov rdx, rcx
    call spotless_ad_media_entry
    pop rbx
    ret
.section .note.GNU-stack,"",@progbits
