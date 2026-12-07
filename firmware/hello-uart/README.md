# hello-uart

Bare-metal USART2 test for the STM32F407 Discovery. No HAL, no RTOS: direct register access, a minimal vector table and startup code. It exists to prove the serial path through the Pico 2 debugprobe before moving to RTEMS.

## Behaviour

| Event | Output | LED |
|---|---|---|
| Boot | `STM32F407 ready. Press the USER button.` | none |
| About every second | `alive` | orange (PD13) toggles |
| USER button press (PA0) | `Hello from STM32F407, button press #N` | green (PD12) toggles |
| Byte received on PA3 | echoed back | none |

## Settings

- USART2 on PA2 (TX) and PA3 (RX), AF7, 115200 8N1
- Clock: 16 MHz HSI (reset default), `BRR = 0x8B`
- Linker script places code at `0x08000000` (1 MB flash) and RAM at `0x20000000` (128 KB)

## Build and flash

Requires `arm-none-eabi-gcc` and OpenOCD.

```bash
make          # builds build/hello.elf and build/hello.bin
make flash    # programs through the on-board ST-LINK
make clean
```

Then open the console as described in [../../docs/uart-echo-test.md](../../docs/uart-echo-test.md).

## Check the peripheral without a console

```bash
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "init" \
  -c "mdw 0x40004400 4" -c "mdw 0x40020000 1" -c "mdw 0x40020020 1" -c "exit"
```

Expected: USART2 SR `0xC0`, BRR `0x8B`, CR1 `0x200C`, GPIOA MODER bits 7:4 = `0xA`, AFRL `0x7700`.
