# UART echo test

Two tests: first the Pico alone (loopback), then the full path to the STM32. Firmware used: [`firmware/hello-uart`](../firmware/hello-uart).

Console command used below:

```bash
picocom -b 115200 /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01
```

## Test 1: Pico loopback

Checks the PC to Pico path with no STM32 involved.

1. With the Pico unplugged, connect a jumper between **GP4 (pin 6) and GP5 (pin 7)**.
2. Plug the Pico in and open the console.
3. Type `abc`. It should appear on screen. picocom has local echo off, so anything displayed came back through the Pico.
4. Remove the jumper and type `abc` again. Nothing should appear.
5. Exit with `Ctrl+A`, then `Ctrl+X`.

Result: PASS if the text appears only while the jumper is in.

## Test 2: STM32 console

Checks the full path PC, Pico, UART, STM32 and back.

Requirements:

- Wiring as in [pico2-setup.md](pico2-setup.md): GP4 to PA3, GP5 to PA2, GND to GND, jumper removed.
- Firmware flashed with `make flash` in `firmware/hello-uart`. It uses USART2 at 115200 8N1 on the 16 MHz HSI clock and:
  - prints `STM32F407 ready. Press the USER button.` at boot
  - prints `alive` about every second and toggles the orange LED (PD13)
  - prints `Hello from STM32F407, button press #N` on each USER button press and toggles the green LED (PD12)
  - echoes every received byte

Steps:

1. Open the console and keep it open for at least 5 seconds.
2. Press the black reset button on the Discovery. The banner should appear.
3. Press the blue USER button. A numbered line should appear for each press.
4. Type characters. Each one should come back from the STM32.

Expected output:

```text
STM32F407 ready. Press the USER button.
alive
alive
Hello from STM32F407, button press #1
Hello from STM32F407, button press #2
alive
```

Result: PASS if the banner, heartbeat, button lines and echo all appear.

## Results

| Check | Result |
|---|---|
| Test 1: Pico loopback | PASS |
| Banner after reset | PASS |
| `alive` heartbeat | PASS |
| Button counter (#1 to #19) | PASS |
| Typed character echo (PA3 RX) | PASS |

USART2 registers read through OpenOCD matched the expected values: SR `0xC0`, BRR `0x8B`, CR1 `0x200C`, GPIOA MODER bits 7:4 = `0xA`, AFRL `0x7700`.

Known quirks:

- A few garbage characters appear when picocom opens the port or the board resets.
- The button counter sometimes jumps by two because of contact bounce. Increase the `delay()` after a press or wait for release.

## If it fails

- **Nothing appears:** check TX and RX are crossed and GND is connected, then repeat Test 1. If you use `/dev/ttyACM0`, make sure it is the debugprobe and not the ST-LINK. Use the by-id path.
- **Orange LED blinks but console is silent:** the firmware runs, so the problem is wiring or the Pico side. Swap the two signal wires and check continuity with a multimeter.
- **Garbage characters:** baud rate mismatch. This happens when the firmware changes the system clock without recomputing the baud divisor.
- **Banner but no echo:** the STM32 TX works but RX does not. Check the GP4 to PA3 wire.
- **ST-LINK missing from `lsusb`:** see the USB troubleshooting note in [pico2-setup.md](pico2-setup.md).
