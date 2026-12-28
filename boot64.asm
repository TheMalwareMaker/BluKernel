; Avvio a 32 bit (Multiboot) e passaggio in modalita' 64 bit
bits 32
section .multiboot
align 4
    dd 0x1BADB002
    dd 0x00000003
    dd -(0x1BADB002 + 0x00000003)

section .text
global _start
extern kmain
_start:
    cli
    cld
    mov esp, stack_top

    mov eax, 0x80000000         ; la CPU supporta i 64 bit?
    cpuid
    cmp eax, 0x80000001
    jb no64
    mov eax, 0x80000001
    cpuid
    bt edx, 29
    jnc no64

    mov eax, pdpt               ; tabelle di pagine: primo GiB 1:1
    or eax, 3
    mov [pml4], eax
    mov eax, pd
    or eax, 3
    mov [pdpt], eax
    mov ecx, 0
.map:
    mov eax, ecx
    shl eax, 21
    or eax, 0x83                ; presente, scrivibile, pagina da 2 MiB
    mov [pd + ecx * 8], eax
    inc ecx
    cmp ecx, 512
    jne .map

    mov eax, pml4
    mov cr3, eax
    mov eax, cr4
    or eax, 1 << 5              ; PAE
    mov cr4, eax
    mov ecx, 0xC0000080         ; EFER
    rdmsr
    or eax, 1 << 8              ; long mode
    wrmsr
    mov eax, cr0
    or eax, 1 << 31             ; paging
    mov cr0, eax
    lgdt [gdt_ptr]
    jmp 0x08:long_mode

no64:
    mov esi, msg
    mov edi, 0xB8000
    mov ah, 0x4F
.next:
    lodsb
    test al, al
    jz .halt
    stosw
    jmp .next
.halt:
    hlt
    jmp .halt

bits 64
long_mode:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov fs, ax
    mov gs, ax
    mov rsp, stack_top
    call kmain
.halt:
    hlt
    jmp .halt

section .rodata
msg: db "Questa CPU non supporta i 64 bit: scegli la versione a 32 bit.", 0
align 8
gdt:
    dq 0
    dq 0x00AF9A000000FFFF       ; codice 64 bit
    dq 0x00CF92000000FFFF       ; dati
gdt_ptr:
    dw $ - gdt - 1
    dd gdt

section .bss
align 4096
pml4: resb 4096
pdpt: resb 4096
pd:   resb 4096
    resb 16384
stack_top:
section .note.GNU-stack noalloc noexec nowrite progbits
