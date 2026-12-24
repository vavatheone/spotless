.intel_syntax noprefix
.section .text,"ax",@progbits
.global spotless_http_filter
.type spotless_http_filter,@function

/* Called in place of httpio_format_request_header at the pinned call site. */
spotless_http_filter:
    sub rsp, 8

    /* Eevee's core ad endpoints: /ads (including bare suffix) and /ad-logic/. */
    mov rdi, qword ptr [rbx + 0x170]
    lea rsi, [rip + ads_token]
    call has_path_segment
    test eax, eax
    jne blocked

    mov rdi, qword ptr [rbx + 0x170]
    lea rsi, [rip + ad_logic_token]
    call has_path_segment
    test eax, eax
    jne blocked

    /* Esperanto in-stream ad RPCs share a path segment with a dotted service name. */
    mov rdi, qword ptr [rbx + 0x170]
    lea rsi, [rip + esperanto_ads_token]
    call contains_substring
    test eax, eax
    jne blocked

    /* The Eevee URL classifier also covers the dedicated ad telemetry host. */
    lea rdi, [rbx + 0xd8]
    lea rsi, [rip + aet_token]
    call contains_substring
    test eax, eax
    jne blocked

pass_request:
    add rsp, 8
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

/* Match a complete slash-delimited path segment, including a terminal segment. */
has_path_segment:
    test rdi, rdi
    je segment_false
    test rsi, rsi
    je segment_false
    cmp byte ptr [rsi], 0
    je segment_false
    mov r10, rdi
segment_scan:
    cmp byte ptr [rdi], 0
    je segment_false
    cmp rdi, r10
    je segment_candidate
    cmp byte ptr [rdi - 1], 0x2f
    jne segment_next
segment_candidate:
    mov r8, rdi
    mov r9, rsi
segment_compare:
    mov al, byte ptr [r8]
    mov dl, byte ptr [r9]
    test dl, dl
    je segment_end
    cmp al, dl
    jne segment_next
    inc r8
    inc r9
    jmp segment_compare
segment_end:
    cmp byte ptr [r8], 0
    je segment_true
    cmp byte ptr [r8], 0x2f
    je segment_true
segment_next:
    inc rdi
    jmp segment_scan
segment_true:
    mov eax, 1
    ret
segment_false:
    xor eax, eax
    ret

/* Match a fixed substring without calling any external function. */
contains_substring:
    test rdi, rdi
    je substring_false
    test rsi, rsi
    je substring_false
    cmp byte ptr [rsi], 0
    je substring_false
    mov r10, rdi
substring_scan:
    cmp byte ptr [r10], 0
    je substring_false
    mov r8, r10
    mov r9, rsi
substring_compare:
    mov dl, byte ptr [r9]
    test dl, dl
    je substring_true
    mov al, byte ptr [r8]
    test al, al
    je substring_next
    cmp al, dl
    jne substring_next
    inc r8
    inc r9
    jmp substring_compare
substring_next:
    inc r10
    jmp substring_scan
substring_true:
    mov eax, 1
    ret
substring_false:
    xor eax, eax
    ret

ads_token:
    .asciz "ads"
ad_logic_token:
    .asciz "ad-logic"
esperanto_ads_token:
    .asciz "spotify.ads.esperanto.proto"
aet_token:
    .asciz "aet.spotify.com"

.size spotless_http_filter, .-spotless_http_filter
.section .note.GNU-stack,"",@progbits
