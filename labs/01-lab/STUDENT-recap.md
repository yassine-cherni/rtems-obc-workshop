# Lab 01 recap: what just happened

You wrote a small RTEMS program, built it, and ran it on a microcontroller. This page explains each step so that nothing is magic.

## 1. The whole path in one picture

```text
  init.c  board.c            your code
      |        |
      v        v
   arm-rtems7-gcc            compile: C to machine code (.o files)
      |
      v
   arm-rtems7-gcc (link)  <--  librtemsbsp.a   the BSP
      |                   <--  librtemscpu.a   the RTEMS kernel and libraries
      |                   <--  linker script   the memory map
      v
  led_counter.exe            an ELF file: code, data, symbols, debug info
      |
      v
   arm-rtems7-objcopy        strip everything except the bytes for the chip
      |
      v
  led_counter.bin            raw bytes, no addresses
      |
      v
   OpenOCD + ST-LINK         write the bytes at 0x08000000 in flash
      |
      v
  STM32F407 flash  ->  reset  ->  BSP start code  ->  RTEMS  ->  Init()
```

## 2. Why RTEMS needs a BSP

The RTEMS kernel knows how to schedule tasks, use semaphores and message queues, and count time. It does not know your chip. A real board needs answers to questions like these:

| Question | Who answers it |
|---|---|
| Where does the first instruction run, and what does the vector table look like? | BSP start code and linker script |
| How much flash and RAM exist, and at which addresses? | BSP linker script |
| How is the clock tree set up? | BSP (`rcc.c`, 16 MHz from the internal oscillator here) |
| What generates the periodic tick? | BSP clock driver (the Cortex-M SysTick timer) |
| How are interrupts routed? | BSP interrupt code (the Cortex-M NVIC) |
| How does `printf` reach a pin? | BSP console driver (a USART) |
| How do I switch a GPIO pin? | BSP helpers in `<bsp/io.h>` |

So the software is stacked in three layers:

```text
  Your application      init.c, board.c        you write this
  RTEMS kernel          tasks, clock, ...      same for every board
  BSP                   start, link, drivers   specific to arm/stm32f4
  Hardware              STM32F407
```

The kernel stays identical across boards. Moving to another board means choosing another BSP, not rewriting the kernel. In this lab `board.c` uses the BSP GPIO functions (`stm32f4_gpio_set_config`, `stm32f4_gpio_set_output`, `stm32f4_gpio_get_input`) instead of hard coded register addresses, which is exactly what a BSP is for.

## 3. How the BSP was built

You did not build it during the lab. It was built once, while the Docker image was created. The steps are in `docker/Dockerfile`:

1. **Toolchain.** The RTEMS Source Builder built the cross compiler `arm-rtems7-gcc` with binutils, GDB and Newlib. It runs on your PC but produces code for ARM.
2. **BSP configuration.** A file `config.ini` selects the BSP and its options:

   ```ini
   [arm/stm32f4]
   STM32F4_ENABLE_USART_2 = True
   ```

3. **Build and install.** `./waf configure`, `./waf` and `./waf install` compile the kernel and the BSP and copy the results to `/opt/rtems/7`.

Look at what was installed:

```bash
ls /opt/rtems/7/arm-rtems7/stm32f4/lib
```

The two libraries to look for are `librtemsbsp.a` (the BSP) and `librtemscpu.a` (the kernel and the C library glue). Next to them you find the linker scripts, and in `lib/include` the headers such as `bsp.h`, `bsp/io.h` and `bspopts.h`.

`bspopts.h` records the options chosen at configure time. Your code and the BSP sources are compiled against it. If it says `#define STM32F4_ENABLE_USART_2 1`, the USART2 console driver is part of `librtemsbsp.a`.

### Why USART2 is enabled even though this lab uses no serial port

In the stm32f4 BSP every USART is off by default, and the console driver only contains the ports that were switched on. Two things follow:

- Enabling USART2 gives the exact wiring of this workshop for free. The BSP start code configures PA2 as TX and PA3 as RX, both alternate function 7, and the default speed is 115200 baud. That matches the Pico 2 wiring, so Lab 02 can use `printf` without any extra setup.
- The BSP initializes the first console port during startup, whether or not your program prints anything. A BSP built with no USART enabled would have an empty port table at that moment. An application on such a BSP is not safe to run.

Changing a BSP option means rebuilding and reinstalling the BSP. It is not something an application can change at link time.

## 4. How your program was built and linked

`rtems-build` runs `waf configure` and `waf` for you. The RTEMS Waf support adds compiler flags that point at the installed BSP (its library directory and its CPU flags for the Cortex-M4). Run `rtems-build -v` to see the real commands and find these three stages.

**Compile.** Each `.c` file becomes an object file. The compiler does not yet know where anything lives in memory.

**Application configuration.** `init.c` ends with `#define CONFIGURE_...` lines and `#include <rtems/confdefs.h>`. That header turns your macros into kernel data tables (how many tasks, which drivers, the tick length, which function is the first task). Without them the kernel does not know what your application needs.

**Link.** The linker combines your objects with `librtemsbsp.a` and `librtemscpu.a`, pulling in only the parts that are used. Then the linker script decides the addresses:

| Region | Address | Size | Content |
|---|---|---|---|
| ROM_INT | `0x00000000` | 1 MB | code, read only data, initial values of variables |
| RAM_INT | `0x20000000` | 128 KB | variables, stacks, heap, RTEMS work area |

At power up the Cortex-M4 reads two words from the start of memory: the initial stack pointer and the address of the reset handler. That handler belongs to the BSP. It prepares RAM and then calls into the RTEMS startup, which creates your `Init` task. Check that your function made it into the image:

```bash
arm-rtems7-nm build/arm-rtems7-stm32f4/led_counter.exe | grep Init
```

## 5. From ELF to binary

`led_counter.exe` is an ELF file. It contains much more than the chip needs:

| Part of the ELF | Used by |
|---|---|
| Code and data bytes with their addresses | the chip, in the end |
| Symbol table (function and variable names) | `nm`, GDB |
| Debug information (line numbers, types) | GDB |
| Section and segment headers | linker, loader, `readelf` |

Flash memory only stores bytes. `arm-rtems7-objcopy -O binary` keeps the loadable bytes, drops everything else, and writes them one after another, starting from the lowest load address. The result, `led_counter.bin`, has no header and no address inside it. That is why the flash command needs an address: you tell OpenOCD where the first byte goes.

### Why 0x08000000 when the linker script says 0x00000000

The linker script places the code at `0x00000000`. The flash memory of the STM32F4 physically lives at `0x08000000`. When the board boots from flash (the normal case), the chip also shows the flash at `0x00000000`, as an alias of the same memory. So the same bytes are visible at both addresses.

- The linker used the alias, because that is where the processor looks first after reset.
- We write the bytes to the real flash address `0x08000000`.

OpenOCD would take the load addresses straight from the ELF if you gave it the `.exe`. Those start at `0x00000000`, which is the alias and not the flash bank it knows about. Converting to `.bin` and giving the flash address explicitly avoids the problem. The `.exe` is still useful afterwards: GDB reads its symbols while the board runs the `.bin`.

Compare the sizes to see how much was stripped:

```bash
ls -l build/arm-rtems7-stm32f4/led_counter.exe build/arm-rtems7-stm32f4/led_counter.bin
```

## 6. How the program works

- `board_init()` asks the BSP to enable the GPIOD and GPIOA clocks and to configure PD12 to PD15 as outputs and PA0 as an input. Both pin groups are described with `stm32f4_gpio_config`.
- `Init` is the first task RTEMS runs. It creates a second task, starts it, and ends itself with `rtems_task_exit()`. An RTEMS `Init` task must never simply return.
- `button_task` runs at a lower priority than `Init`. Every 10 ms it reads the button through `board_button_pressed()` and then sleeps with `rtems_task_wake_after()`. Sleeping lets the idle task run and keeps the CPU free for other tasks in later labs.
- The tick is set to 1 ms with `CONFIGURE_MICROSECONDS_PER_TICK 1000`. The default tick is 10 ms, which would turn the 10 ms polling period into exactly one tick. A 1 ms tick gives finer timing for the later labs.
- Debouncing: a mechanical button bounces for a few milliseconds when pressed. The task changes its idea of the button state only after reading the new level three times in a row (30 ms).
- Counting: `lit = (lit + 1) % 5` goes 0, 1, 2, 3, 4, 0. `board_leds_show(lit)` lights the first `lit` LEDs.

## 7. Try it yourself

1. Make the counter go down on each press instead of up, and rebuild.
2. Change the LED order so the blue LED lights first. Which array do you edit?
3. Raise `DEBOUNCE_SAMPLES` to 20. How does the button feel? Lower it to 1 and press the button many times. Do you see presses counted twice?
4. Change `POLL_PERIOD_MS` to 200 and tap the button quickly. What happens, and why?
5. Find the link command with `rtems-build -v` and list the libraries it uses.
