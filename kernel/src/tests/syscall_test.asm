bits 64

global sys_read

sys_read:
    push rax
    push rdi
    push r10
    push r11

    mov rdi, [rsp + 40]     ; arg1 (file descriptor from caller's stack)
    mov rax, 2              ; syscall_num = 2 (read)
    int 0x80                ; enters handle_syscall

    add rsp, 8              ; keep new r11 (buf)
    pop r10                 ; restore original r10
    pop rdi                 ; restore original rdi
    pop rax                 ; restore original rax
    ret

