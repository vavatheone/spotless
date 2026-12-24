.intel_syntax noprefix
.section .entry,"ax",@progbits
.global spotless_graph_entry
.type spotless_graph_entry,@function
spotless_graph_entry:
    push rdi
    movabs rax, 0x496f70
    call rax
    push rax
    sub rsp, 8
    mov rdi, qword ptr [rsp + 16]
    call spotless_graph_filter
    add rsp, 8
    pop rax
    add rsp, 8
    ret
.size spotless_graph_entry, .-spotless_graph_entry
.section .note.GNU-stack,"",@progbits
