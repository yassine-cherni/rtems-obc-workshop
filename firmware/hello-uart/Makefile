.RECIPEPREFIX = >
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

CFLAGS  = -mcpu=cortex-m4 -mthumb -O1 -g -Wall -Wextra -ffreestanding -fno-builtin
LDFLAGS = -T link.ld -nostdlib -Wl,--gc-sections

all: build/hello.elf build/hello.bin

build/hello.elf: src/startup.c src/main.c link.ld
> mkdir -p build
> $(CC) $(CFLAGS) $(LDFLAGS) src/startup.c src/main.c -o $@
> $(SIZE) $@

build/hello.bin: build/hello.elf
> $(OBJCOPY) -O binary $< $@

flash: build/hello.elf
> openocd -f interface/stlink.cfg -f target/stm32f4x.cfg \
>   -c "program build/hello.elf verify reset exit"

clean:
> rm -rf build

.PHONY: all flash clean
