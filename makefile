CC = gcc
CFLAGS = -ffreestanding -fno-pie -fno-stack-protector -mgeneral-regs-only -O2 -Wall -Wextra

all: kernel32.elf kernel64.elf

boot32.o: boot.asm
	nasm -f elf32 $< -o $@

kernel32.o: kernel.c
	$(CC) -m32 $(CFLAGS) -c $< -o $@

kernel32.elf: boot32.o kernel32.o linker.ld
	ld -m elf_i386 -T linker.ld -o $@ boot32.o kernel32.o

boot64.o: boot64.asm
	nasm -f elf64 $< -o $@

kernel64.o: kernel.c
	$(CC) -m64 -mno-red-zone $(CFLAGS) -c $< -o $@

# GRUB multiboot vuole un contenitore ELF32
kernel64.elf: boot64.o kernel64.o linker.ld
	ld -m elf_x86_64 -T linker.ld -o kernel64.tmp boot64.o kernel64.o
	objcopy -O elf32-i386 kernel64.tmp $@

minios.iso: kernel32.elf kernel64.elf grub.cfg
	mkdir -p iso/boot/grub
	cp kernel32.elf kernel64.elf iso/boot/
	cp grub.cfg iso/boot/grub/grub.cfg
	grub-mkrescue -o $@ iso

run: minios.iso
	qemu-system-x86_64 -cdrom minios.iso -rtc base=localtime

clean:
	rm -rf *.o *.elf *.tmp minios.iso iso
