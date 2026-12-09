CXX ?= g++
LD ?= ld

BUILD_DIR := build
KERNEL := $(BUILD_DIR)/kernel.elf
ISO := $(BUILD_DIR)/def-not-linux.iso

CPP_SOURCES := $(shell find kernel/src -type f -name '*.cpp' | sort)
ASM_SOURCES := $(shell find kernel/src -type f -name '*.S' | sort)
OBJECTS := $(patsubst %.cpp,$(BUILD_DIR)/obj/%.o,$(CPP_SOURCES)) \
	       $(patsubst %.S,$(BUILD_DIR)/obj/%.o,$(ASM_SOURCES))
DEPS := $(patsubst %.cpp,$(BUILD_DIR)/obj/%.d,$(CPP_SOURCES))

CPPFLAGS := -Ikernel/include
CXXFLAGS := -std=c++23 -O2 -Wall -Wextra -Wpedantic \
	-ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics \
	-fno-use-cxa-atexit -fno-stack-protector -fno-pic -fno-pie \
	-fno-asynchronous-unwind-tables -fno-unwind-tables -fno-builtin \
	-m64 -mcmodel=small -mno-red-zone -mgeneral-regs-only \
	-mno-mmx -mno-sse -mno-sse2

.PHONY: all kernel iso run clean

all: kernel
kernel: $(KERNEL)

$(KERNEL): $(OBJECTS) kernel/linker/x86_64.ld
	$(LD) -nostdlib -static -z max-page-size=0x1000 \
	    -T kernel/linker/x86_64.ld --build-id=none -o $@ $(OBJECTS)
	@file $@

$(BUILD_DIR)/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR)/obj/%.o: %.S
	@mkdir -p $(dir $@)
	$(CXX) -m64 -ffreestanding -fno-pic -fno-pie -c $< -o $@

iso: $(ISO)
$(ISO): $(KERNEL) grub/grub.cfg scripts/make-iso.sh
	bash scripts/make-iso.sh "$(KERNEL)" "$@"

run: $(ISO)
	qemu-system-x86_64 -M q35 -m 256M -cdrom $(ISO) -boot d \
	    -display gtk -serial stdio -no-reboot -no-shutdown

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
