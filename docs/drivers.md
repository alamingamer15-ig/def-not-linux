# Driver architecture and current support

## Compatibility target

Linux driver compatibility is not provided by naming Linux headers or by accepting
an arbitrary `.ko`. A Linux driver depends on a particular kernel release,
configuration, architecture, compiler ABI, and the services it calls. openDNX
must implement compatible subsystem contracts before a driver can run.

The initial target is a deliberately small x86-64 Linux 7.2-inspired module
profile. It is not yet a drop-in Linux driver environment.

## In-tree hardware driver

The first separated in-tree driver is the polling 8250/16550-compatible UART:

- `kernel/src/drivers/serial/uart16550.c`
- `kernel/include/drivers/serial/uart16550.h`
- Exposes byte and buffer I/O and registers the first serial port as
  `ttyS0` in the device registry.
- Configures 8N1, the divisor latch, FIFO, modem-control outputs, and disables
  UART interrupts. This is a polling console/input driver, not an interrupt-driven
  TTY implementation and not a complete Linux serial8250 port.
- The x86-64 kernel console and Linux `read(0)` / `write(1,2)` test path use
  the shared driver instead of duplicating COM1 register access.

The second separated in-tree driver is a polling PS/2 keyboard:

- `kernel/src/drivers/input/ps2_keyboard.c`
- `kernel/include/drivers/input/ps2_keyboard.h`
- Registers `keyboard0` as an input-class device when an i8042-compatible
  controller is detected.
- Translates common set-1 make/break codes, shift and caps-lock state into a
  bounded character queue. It polls the controller and does not yet use IRQ 1,
  implement full TTY line discipline, support arbitrary layouts, or handle
  USB keyboards.

The existing PIC, PIT, and local APIC code remain architecture-specific
interrupt/timer controller drivers. They are not yet integrated with a general
Linux IRQ-domain or clockevent/clocksource framework.

## Existing infrastructure

- x86-64 PCI configuration mechanism #1: scans buses 0..255 and records up to 256 functions, including IDs, class codes, interrupt pins/lines and raw BAR values. It does not size or assign BARs, enable bus mastering, configure bridges, use ACPI MCFG/ECAM, or bind drivers. Configuration access is serialized. This is discovery groundwork, not yet a Linux PCI subsystem.

- Device registry: reference-counted named devices and operation tables.
- Block I/O: bounded read/write/flush interface, without a hardware bus driver.
- x86-64 interrupt dispatch: legacy PIC IRQ routing and local-APIC IPIs.
- Initial Linux IRQ API: `request_irq`, `free_irq`, and `synchronize_irq`
  for legacy PIC lines 0..15, with shared/exclusive registration and bounded
  hard-IRQ handler chains. Threaded IRQs, trigger configuration, MSI/MSI-X,
  affinity and full IRQ-domain support are not implemented.
- Initial Linux spinlock compatibility: `spinlock_t`, `raw_spinlock_t`,
  `spin_lock`, `spin_unlock`, `spin_trylock`, and IRQ-save variants map to
  the kernel's atomic spinlock implementation. Lockdep, queued spinlocks,
  bottom-half locking and the wider Linux locking API are not implemented.
- Timer: scheduler-tick based software timers.

## Required work before broader Linux driver ports

1. PCI configuration-space access, bus enumeration, resource assignment and
   managed device binding.
2. Linux-like driver core: bus/device/driver matching, probe/remove, device
   references, sysfs-like attributes and hotplug lifecycle.
3. IRQ descriptors/domains, threaded handlers, MSI/MSI-X and synchronization.
4. DMA mapping/coherency APIs, IOMMU policy, scatter-gather and DMA pools.
5. MMIO mapping and resource ownership.
6. Workqueues, completions, wait queues, timers, tasklets and bottom halves.
7. Firmware/device-tree/ACPI resource interfaces.
8. Networking, block, input, TTY, USB and graphics subsystem contracts.
9. Exact module ABI, symbol CRC database, module parameters, namespace and
   dependency handling, and real module build/load tests.

Do not treat an upstream Linux driver as compatible until it has been built
against the declared openDNX compatibility headers and exercised on a matching
emulated or physical device.
