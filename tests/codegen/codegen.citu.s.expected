.intel_syntax noprefix
.data
.globl citu_var_x
.balign 2
citu_var_x:
    .word 0
.globl citu_var_y
.balign 2
citu_var_y:
    .word 0
.balign 2
citu_t1:
    .word 0
.balign 2
citu_t2:
    .word 0
.text
.globl main
main:
    mov ax, 2
    mov dx, 3
    add ax, dx
    mov WORD PTR [rip + citu_t1], ax
    mov ax, WORD PTR [rip + citu_t1]
    mov WORD PTR [rip + citu_var_x], ax
    mov ax, WORD PTR [rip + citu_var_x]
    mov dx, 1
    add ax, dx
    mov WORD PTR [rip + citu_t2], ax
    mov ax, WORD PTR [rip + citu_t2]
    mov WORD PTR [rip + citu_var_y], ax
    xor eax, eax
    ret
