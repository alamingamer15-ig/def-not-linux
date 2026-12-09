CXX ?= g++
LD ?= ld

BUILD_DIR := build
KERNEL := $(BUILD_DIR)/kernel.elf
ISO := $(BUILD_DIR)/def-not-linux.iso

SOURCES := $(shell find kernel/src -type f -name '*.cpp' | sort)
OBJECTS := $(patsubst %.cpp,$(BUILD_DIR)/obj/%.o,$(SOURCES))
DEPS := $(OBJECTS:.o=.d)

CPPFLAGS := -Ikernel/include
CXXFLAGS := -std=c++23 -O2 -Wall -Wextra -Wpedantic \
	-ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics \
	-fno-use-cxa-atexit -fno-stack-protector -fno-pic -fno-pie \
	-fno-asynchronous-unwind-tables -fno-unwind-tables -fno-builtin \
	-m64 -mcmodel=kernel -mno-red-zone -mgeneral-regs-only \
	-mno-mmx -mno-sse -mno-sse2

.PHONY: all kernel iso run clean

all: kernel

kernel: $(KERNEL)

$(KERNEL): $(OBJECTS) kernel/linker/x86_64.ld
	@mkdir -p $(dir $@)
	$(LD) -nostdlib -static -z max-page-size=0x1000 \
		-T kernel/linker/x86_64.ld --build-id=none \
		-o $@ $(OBJECTS)
	@file $@

$(BUILD_DIR)/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

iso: $(ISO)

$(ISO): $(KERNEL) limine/limine.conf scripts/make-iso.sh
	LIMINE_DIR="$${LIMINE_DIR:-build/limine}" scripts/make-iso.sh "$(KERNEL)" "$@"

run: $(ISO)
	qemu-system-x86_64 -M q35 -m 256M -cdrom $(ISO) -boot d \
		-display gtk -serial stdio -no-reboot -no-shutdown

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
