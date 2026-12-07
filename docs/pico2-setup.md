# Pico 2 setup (debugprobe as USB-UART console)

The Raspberry Pi Pico 2 runs the official **debugprobe** firmware. It gives a USB serial port on the PC bridged to a hardware UART, so you can see what the STM32 prints. It follows the baud rate set by your terminal. No custom firmware is needed.

## Links

- Debugprobe releases: https://github.com/raspberrypi/debugprobe/releases
- Pico 2 pinout: https://pico2.pinout.xyz/

Use the file `debugprobe_on_pico2.uf2`. The plain `debugprobe_on_pico.uf2` is for the original Pico and will not work on a Pico 2.

## Wiring

Both boards use 3.3 V logic, so no level shifter is needed.

| Pico 2 | STM32F4 Discovery |
|---|---|
| GP4 (pin 6, UART TX) | PA3 (USART2 RX) |
| GP5 (pin 7, UART RX) | PA2 (USART2 TX) |
| GND (pin 3) | GND |

TX goes to RX and RX goes to TX. Do not connect VBUS or 3V3 between the boards. Power the Discovery from its own USB port.

![Wiring between the STM32F4 Discovery and the Pico 2](images/wiring_stm32f4_RPI-pico2.jpg)

Optional SWD pins used by debugprobe: GP2 (SWCLK, pin 4) and GP3 (SWDIO, pin 5).

## Flashing on Void Linux

picotool is not packaged in Void, so use the mount method.

1. Unplug the Pico 2. Hold **BOOTSEL**, plug it in, then release the button.
2. Check bootloader mode:

   ```bash
   lsusb | grep 2e8a        # expect 2e8a:000f (RP2350 Boot)
   lsblk -o NAME,SIZE,LABEL,FSTYPE,MOUNTPOINT
   ```

3. Mount the drive (labelled `RP2350`, about 128 MB) and copy the UF2:

   ```bash
   sudo mkdir -p /mnt/pico
   sudo mount /dev/sda1 /mnt/pico        # use the device lsblk showed
   sudo cp ~/Downloads/debugprobe_on_pico2.uf2 /mnt/pico/
   sync
   ```

   The board reboots by itself and the drive disappears.

4. Verify:

   ```bash
   lsusb | grep 2e8a        # expect 2e8a:000c Debugprobe on Pico (CMSIS-DAP)
   ls -l /dev/serial/by-id/
   ```

## Finding the right port

The Discovery's ST-LINK also exposes a serial port, so the number `/dev/ttyACM0` can belong to either board and changes with plug order. Use the stable by-id path of the debugprobe UART instead:

```bash
ls -l /dev/serial/by-id/
# usb-Raspberry_Pi_Debugprobe_on_Pico__CMSIS-DAP__<serial>-if01   <- the Pico console
# usb-STMicroelectronics_STM32_STLink_<serial>-if02               <- ST-LINK, not wired to USART2
```

Always use the `Debugprobe ... -if01` entry. The ST-LINK virtual COM port on this board is not connected to USART2, so it stays silent.

## Opening the console

```bash
picocom -b 115200 /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01
```

picocom keys (press `Ctrl+A` first):

| Key | Action |
|---|---|
| `Ctrl+X` | Exit |
| `Ctrl+C` | Toggle local echo |
| `Ctrl+H` | Help |

Keep local echo off while testing, otherwise you cannot tell whether text came back from the device. A few garbage characters when the port is first opened or the board resets are normal.

Headless check without picocom:

```bash
P=$(ls /dev/serial/by-id/*Debugprobe*-if01)
stty -F $P 115200 raw -echo
timeout 8 cat $P | xxd
```

## Troubleshooting

- **No debugprobe port:** check `lsusb | grep 2e8a` and try another USB cable (some are charge only).
- **Permission denied:** add yourself to the serial group (`sudo usermod -aG dialout $USER`) and log in again.
- **Port busy:** run `fuser <port>` to find the process holding it.
- **ST-LINK stops enumerating or `dmesg` shows `-71` errors:** the laptop USB port or controller is stuck. Replugging did not clear it, a reboot did. Plug both USB cables in before connecting the jumper wires.
- **Firmware runs but the console is silent:** confirm the STM32 side first with `openocd ... -c "init" -c "mdw 0x40004400 4"`. A healthy USART2 shows SR `0xC0`, BRR `0x8B`, CR1 `0x200C`. If those are right, check the crossing of TX and RX and the common GND.
