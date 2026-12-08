# Lab 01: Build chain

Build an RTEMS application against the `arm/stm32f4` BSP, turn the executable into a flashable binary, and run it on the STM32F407 Discovery.

Result: each press of the USER button lights one more LED (green, orange, red, blue). The fifth press switches all LEDs off and the count starts again.

The explanations (why a BSP, how it was built and linked, ELF versus binary) are in [STUDENT-recap.md](STUDENT-recap.md). This file only lists the commands.

## 1. Start the environment

On the host, from the repository root:

```bash
./run.sh
```

## 2. Check the toolchain and the BSP

```bash
arm-rtems7-gcc -dumpversion
```

```bash
ls /opt/rtems/7/arm-rtems7/stm32f4/lib
```

```bash
grep STM32F4 /opt/rtems/7/arm-rtems7/stm32f4/lib/include/bspopts.h
```

The last command must show `#define STM32F4_ENABLE_USART_2 1`.

## 3. Build

```bash
cd /work/labs/01-lab
```

```bash
rtems-build
```

The executable is `build/arm-rtems7-stm32f4/led_counter.exe`.

To see the real compiler and linker command lines:

```bash
rtems-build -v
```

## 4. Inspect the ELF

```bash
arm-rtems7-size build/arm-rtems7-stm32f4/led_counter.exe
```

```bash
arm-rtems7-readelf -h build/arm-rtems7-stm32f4/led_counter.exe
```

```bash
arm-rtems7-readelf -l build/arm-rtems7-stm32f4/led_counter.exe
```

```bash
arm-rtems7-nm build/arm-rtems7-stm32f4/led_counter.exe | grep -E " (Init|button_task|board_init)$"
```

## 5. ELF to binary

```bash
arm-rtems7-objcopy -O binary \
  build/arm-rtems7-stm32f4/led_counter.exe \
  build/arm-rtems7-stm32f4/led_counter.bin
```

```bash
ls -l build/arm-rtems7-stm32f4/led_counter.exe build/arm-rtems7-stm32f4/led_counter.bin
```

The `.bin` should be a few tens of kilobytes at most. A size of many megabytes means something is wrong, do not flash it.

## 6. Flash

Connect the Discovery board with the ST-LINK USB cable (mini USB connector), then:

```bash
st-info --probe
```

```bash
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg \
  -c "program build/arm-rtems7-stm32f4/led_counter.bin 0x08000000 verify reset exit"
```

Alternative with the ST-LINK utilities:

```bash
st-flash write build/arm-rtems7-stm32f4/led_counter.bin 0x8000000
```

## 7. Run

The program starts right after flashing. The black RESET button restarts it with all LEDs off.

| Blue USER button presses | LEDs lit |
|---|---|
| 0 | none |
| 1 | green |
| 2 | green, orange |
| 3 | green, orange, red |
| 4 | green, orange, red, blue |
| 5 | none |

## 8. Debug (optional)

Terminal 1, inside the container:

```bash
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg
```

Terminal 2, in another shell in the same container:

```bash
docker exec -it rtems-obc-workshop bash
```

```bash
cd /work/labs/01-lab
```

```bash
arm-rtems7-gdb build/arm-rtems7-stm32f4/led_counter.exe
```

Then in GDB:

```text
target extended-remote :3333
monitor reset halt
hbreak button_task
continue
```

Leave GDB with `quit`.

## 9. Clean

```bash
rm -rf build
```

## Troubleshooting

| Symptom | Check |
|---|---|
| `rtems-build` says no wscript | You are not in `/work/labs/01-lab` |
| `bspopts.h` has no `STM32F4_ENABLE_USART_2` | Your image is older than the lab, run `./run.sh --recreate` after pulling the new image |
| `st-info --probe` finds nothing | Check the ST-LINK USB cable and the group permissions in [docs/container-access.md](../../docs/container-access.md) |
| OpenOCD cannot connect | Close other OpenOCD or debugger sessions that hold the ST-LINK |
| Flash succeeds but no LED reacts | Press RESET once, then press the blue USER button |
| `.bin` is huge | Do not flash it, repeat the build from a clean tree |
