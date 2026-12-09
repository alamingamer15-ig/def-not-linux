#include <stdint.h>
#define PL011_BASE 0x09000000u
#define UART_DR (*(volatile uint32_t *)(uintptr_t)(PL011_BASE + 0x00u))
#define UART_FR (*(volatile uint32_t *)(uintptr_t)(PL011_BASE + 0x18u))
#define UART_IBRD (*(volatile uint32_t *)(uintptr_t)(PL011_BASE + 0x24u))
#define UART_FBRD (*(volatile uint32_t *)(uintptr_t)(PL011_BASE + 0x28u))
#define UART_LCR_H (*(volatile uint32_t *)(uintptr_t)(PL011_BASE + 0x2cu))
#define UART_CR (*(volatile uint32_t *)(uintptr_t)(PL011_BASE + 0x30u))
static void uart_init(void) {
    UART_CR = 0;
    UART_IBRD = 13;
    UART_FBRD = 1;
    UART_LCR_H = (3u << 5) | (1u << 4);
    UART_CR = (1u << 9) | (1u << 8) | 1u;
}
static void uart_putc(char value) {
    while (UART_FR & (1u << 5)) __asm__ volatile("yield");
    UART_DR = (uint32_t)(uint8_t)value;
}
static void uart_write(const char *text) {
    while (*text) {
        if (*text == '\n') uart_putc('\r');
        uart_putc(*text++);
    }
}
__attribute__((noreturn))
void arm64_kernel_main(void) {
    uart_init();
    uart_write("def-not-linux\n");
    uart_write("Architecture: AArch64 (arm64)\n");
    uart_write("Boot: AArch64 Image entry\n");
    uart_write("UART: PL011 initialized\n");
    uart_write("Status: READY\n");
    for (;;) __asm__ volatile("msr daifset, #0xf; wfe");
}
