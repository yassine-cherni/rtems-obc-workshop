/* Prints over USART2 (PA2 TX, PA3 RX, 115200 8N1).
 * - Banner at boot
 * - "alive" heartbeat every second or so (orange LED PD13 toggles too)
 * - A line on each USER button press (PA0), green LED PD12 toggles
 * - Echo of any typed character
 * Clock: 16 MHz HSI (reset default).
 * BRR = 16e6 / (16 * 115200) = 8.68 -> mantissa 8, fraction 11 -> 0x8B
 */
#include <stdint.h>

#define REG(addr) (*(volatile uint32_t *)(addr))

#define RCC_AHB1ENR   REG(0x40023830)
#define RCC_APB1ENR   REG(0x40023840)

#define GPIOA_MODER   REG(0x40020000)
#define GPIOA_IDR     REG(0x40020010)
#define GPIOA_AFRL    REG(0x40020020)

#define GPIOD_MODER   REG(0x40020C00)
#define GPIOD_ODR     REG(0x40020C14)

#define USART2_SR     REG(0x40004400)
#define USART2_DR     REG(0x40004404)
#define USART2_BRR    REG(0x40004408)
#define USART2_CR1    REG(0x4000440C)

#define SR_RXNE (1U << 5)
#define SR_TXE  (1U << 7)

static void uart2_init(void)
{
    RCC_AHB1ENR |= (1U << 0);            /* GPIOA clock */
    RCC_APB1ENR |= (1U << 17);           /* USART2 clock */

    GPIOA_MODER &= ~((3U << 4) | (3U << 6));
    GPIOA_MODER |=  ((2U << 4) | (2U << 6));          /* PA2, PA3 alternate function */
    GPIOA_AFRL  &= ~((0xFU << 8) | (0xFU << 12));
    GPIOA_AFRL  |=  ((7U << 8) | (7U << 12));         /* AF7 = USART2 */

    USART2_BRR = 0x8B;
    USART2_CR1 = (1U << 13) | (1U << 3) | (1U << 2);  /* UE, TE, RE */
}

static void uart2_putc(char c)
{
    while (!(USART2_SR & SR_TXE)) {}
    USART2_DR = (uint8_t)c;
}

static void uart2_puts(const char *s)
{
    while (*s) uart2_putc(*s++);
}

static void uart2_putu(uint32_t v)
{
    char d[10];
    int n = 0;
    do { d[n++] = '0' + (v % 10); v /= 10; } while (v);
    while (n) uart2_putc(d[--n]);
}

static void delay(volatile uint32_t n)   /* rough busy wait for debounce */
{
    while (n--) {}
}

int main(void)
{
    RCC_AHB1ENR |= (1U << 3);                         /* GPIOD clock */
    GPIOD_MODER &= ~((3U << 24) | (3U << 26));
    GPIOD_MODER |=  ((1U << 24) | (1U << 26));        /* PD12 green, PD13 orange outputs */

    uart2_init();

    GPIOA_MODER &= ~(3U << 0);                        /* PA0 input (USER button) */

    uart2_puts("\r\nSTM32F407 ready. Press the USER button.\r\n");

    uint32_t presses = 0;
    uint32_t was_down = 0;
    uint32_t t = 0;

    for (;;) {
        uint32_t down = GPIOA_IDR & 1U;

        if (down && !was_down) {
            presses++;
            GPIOD_ODR ^= (1U << 12);                  /* green LED */
            uart2_puts("Hello from STM32F407, button press #");
            uart2_putu(presses);
            uart2_puts("\r\n");
            delay(120000);
        }

        if (++t > 1000000) {                          /* heartbeat */
            t = 0;
            GPIOD_ODR ^= (1U << 13);                  /* orange LED */
            uart2_puts("alive\r\n");
        }

        was_down = down;

        while (USART2_SR & SR_RXNE) {                 /* echo typed characters */
            uart2_putc((char)USART2_DR);
        }
    }
}
