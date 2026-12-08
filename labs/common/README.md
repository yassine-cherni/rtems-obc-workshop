# Shared workshop protocol definition

`python/obc_protocol.py` is the host-side implementation of the packet and UART-frame profile. Lab 03's console/tests and Lab 05's Docker receiver import it.

The target-side C support (`board.*`, `obc_protocol.*`, `uart_link.*`) is copied into `labs/03-lab/common/` and `labs/04-lab/common/`. Each Waf project therefore builds only sources inside its own lab directory. Keep the duplicated C files and this Python codec synchronized when the packet format or GPIO mapping changes.

## Workshop packet profile

- CCSDS Space Packet primary header: six bytes.
- Workshop secondary header: four-byte big-endian uptime/timestamp, one-byte service and one-byte subservice.
- Housekeeping APID: `0x080`.
- Event APID: `0x081`.
- Telecommand APID: `0x180`.
- Acknowledgement APID: `0x181`.
- Workshop UART envelope: `1A CF FC 1D | packet_length:u16 | CCSDS packet | CRC-16/CCITT-FALSE:u16`.

The UART envelope is workshop-specific framing. It is not a CCSDS transfer frame, and the custom secondary header is not a claim of full ECSS PUS compliance.

## Board pins

- USER button: PA0.
- LEDs: PD12 green, PD13 orange, PD14 red, PD15 blue.
- USART2: PA2 TX and PA3 RX, connected to Pico 2 GP5 RX and GP4 TX respectively.
