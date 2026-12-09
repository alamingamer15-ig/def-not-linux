CC ?= gcc
LD ?= ld

BUILD_DIR := build
KERNEL := $(BUILD_DIR)/kernel.elf
ISO := $(BUILD_DIR)/def-not-linux.iso
X86_KERNEL := $(BUILD_DIR)/kernel-x86.elf
X86_ISO := $(BUILD_DIR)/def-not-linux-x86.iso

C_SOURCES := $(shell find kernel/src -type f -name '*.c' ! -path 'kernel/src/arch/x86/*' | sort)
ASM_SOURCES := $(shell find kernel/src -type f -name '*.S' ! -path 'kernel/src/arch/x86/*' | sort)
OBJECTS := $(patsubst %.c,$(BUILD_DIR)/obj/%.o,$(C_SOURCES)) \
           $(patsubst %.S,$(BUILD_DIR)/obj/%.o,$(ASM_SOURCES))
DEPS := $(patsubst %.c,$(BUILD_DIR)/obj/%.d,$(C_SOURCES))

CPPFLAGS := -Ikernel/include
CFLAGS := -std=c11 -O2 -Wall -Wextra -Wpedantic \
    -ffreestanding -fno-builtin -fno-stack-protector \
    -fno-pic -fno-pie -fno-asynchronous-unwind-tables \
    -fno-unwind-tables -m64 -mcmodel=small -mno-red-zone \
    -mgeneral-regs-only -mno-mmx -mno-sse -mno-sse2

X86_CFLAGS := -m32 -std=c11 -O2 -Wall -Wextra -Wpedantic \
    -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie \
    -fno-asynchronous-unwind-tables -fno-unwind-tables

.PHONY: all kernel iso kernel-x86 iso-x86 run clean

all: kernel kernel-x86
kernel: $(KERNEL)
kernel-x86: $(X86_KERNEL)

$(KERNEL): $(OBJECTS) kernel/linker/x86_64.ld
	$(LD) -nostdlib -static -z max-page-size=0x1000 \
	    -T kernel/linker/x86_64.ld --build-id=none -o $@ $(OBJECTS)
	@file $@

$(BUILD_DIR)/obj/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR)/obj/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) -m64 -ffreestanding -fno-pic -fno-pie -c $< -o $@

$(BUILD_DIR)/x86/boot.o: kernel/src/arch/x86/boot.S
	@mkdir -p $(dir $@)
	$(CC) -m32 -ffreestanding -fno-pic -fno-pie -c $< -o $@

$(BUILD_DIR)/x86/kernel.o: kernel/src/arch/x86/kernel.c
	@mkdir -p $(dir $@)
	$(CC) $(X86_CFLAGS) -c $< -o $@

$(X86_KERNEL): $(BUILD_DIR)/x86/boot.o $(BUILD_DIR)/x86/kernel.o kernel/linker/x86.ld
	$(LD) -m elf_i386 -nostdlib -static -z max-page-size=0x1000 \
	    -T kernel/linker/x86.ld --build-id=none -o $@ $(BUILD_DIR)/x86/boot.o $(BUILD_DIR)/x86/kernel.o
	@file $@

iso: $(ISO)
$(ISO): $(KERNEL) grub/grub.cfg scripts/make-iso.sh
	bash scripts/make-iso.sh "$(KERNEL)" "$@"

iso-x86: $(X86_ISO)
$(X86_ISO): $(X86_KERNEL) grub/grub-x86.cfg scripts/make-x86-iso.sh
	bash scripts/make-x86-iso.sh "$(X86_KERNEL)" "$@"

run: $(ISO)
	qemu-system-x86_64 -M q35 -m 256M -cdrom $(ISO) -boot d \
	    -display gtk -serial stdio -no-reboot -no-shutdown

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
