# Pico 2 setup (debugprobe as USB-UART console)

The Raspberry Pi Pico 2 runs the official **debugprobe** firmware. It gives a USB serial port on the PC (`/dev/ttyACM0`) bridged to a hardware UART, so you can see what the STM32 prints. It follows the baud rate set by your terminal. No custom firmware is needed.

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
   ls -l /dev/ttyACM*
   ```

If the board misbehaves, flash Raspberry Pi's `flash_nuke.uf2` the same way, then flash debugprobe again.

## Opening the console

```bash
picocom -b 115200 /dev/ttyACM0
```

picocom keys (press `Ctrl+A` first):

| Key | Action |
|---|---|
| `Ctrl+X` | Exit |
| `Ctrl+C` | Toggle local echo |
| `Ctrl+H` | Help |

Keep local echo off while testing, otherwise you cannot tell whether text came back from the device.

## Troubleshooting

- **No `/dev/ttyACM0`:** check `lsusb | grep 2e8a` and try another USB cable (some are charge only).
- **Permission denied:** add yourself to the serial group (`sudo usermod -aG dialout $USER`) and log in again.
- **Port busy:** run `fuser /dev/ttyACM0` to find the process holding it.
