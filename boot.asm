; Header Multiboot + punto di ingresso (32 bit)
bits 32
section .multiboot
align 4
    dd 0x1BADB002               ; magic
    dd 0x00000003               ; flag: allinea moduli, info memoria
    dd -(0x1BADB002 + 0x00000003)

section .text
global _start
extern kmain
_start:
    mov esp, stack_top
    cld
    call kmain
.halt:
    cli
    hlt
    jmp .halt

section .bss
align 16
    resb 16384
stack_top:
section .note.GNU-stack noalloc noexec nowrite progbits
