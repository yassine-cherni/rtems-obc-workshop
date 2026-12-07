# UART echo test

Two tests: first the Pico alone (loopback), then the full path to the STM32.

## Test 1: Pico loopback

Checks the PC to Pico path with no STM32 involved.

1. With the Pico unplugged, connect a jumper between **GP4 (pin 6) and GP5 (pin 7)**.
2. Plug the Pico in and open the console:

   ```bash
   picocom -b 115200 /dev/ttyACM0
   ```

3. Type `abc`. It should appear on screen. picocom has local echo off, so anything displayed came back through the Pico.
4. Remove the jumper and type `abc` again. Nothing should appear.
5. Exit with `Ctrl+A`, then `Ctrl+X`.

Result: PASS if the text appears only while the jumper is in.

## Test 2: STM32 echo

Checks the full path PC, Pico, UART, STM32 and back.

Requirements:

- Wiring as in [pico2-setup.md](pico2-setup.md): GP4 to PA3, GP5 to PA2, GND to GND, jumper removed.
- STM32 firmware that uses USART2 at 115200 8N1, prints a banner at start, and echoes every received byte.

Steps:

1. Open `picocom -b 115200 /dev/ttyACM0`.
2. Press the reset button on the Discovery. The banner should appear.
3. Type characters. Each one should come back from the STM32.

Result: PASS if the banner appears and typed characters are echoed.

## If it fails

- **Nothing appears:** check TX and RX are crossed and GND is connected. Repeat Test 1.
- **Garbage characters:** baud rate mismatch. This happens when the firmware changes the system clock without recomputing the baud divisor.
- **Banner but no echo:** the STM32 TX works but RX does not. Check the GP4 to PA3 wire.
