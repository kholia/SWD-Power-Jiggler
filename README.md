# Pico 2 and Pico 2 W SWD Helper

The Pico 2 or Pico 2 W passively watches a separate debug probe's SWD traffic
and briefly cuts power to the target after repeated link failures. The wiring
below works for both boards.

| Pico 2 GPIO | Header pin | Connect to |
| --- | --- | --- |
| GP0 | 1 | Probe and target SWCLK |
| GP1 | 2 | Probe and target SWDIO |
| GP2 | 4 | Target VDD |
| GND | 3 | Probe and target ground |

Power the Pico 2 separately over USB. GP2 drives high during normal operation
and goes high-impedance during the power cut. The onboard LED follows the
GPIO power state. Disconnect the target battery
and any other supply. If the probe has a VTref input, connect it to target VDD
so it can sense the switched rail. Verify that the probe's signal lines do not
back-power the target and that VDD falls below the target's reset threshold
during the cut.

GP2 uses the RP2350's 12 mA drive setting. This setting specifies output
logic-level performance and provides no current limiting. Check the target's
peak startup and running current, and measure VDD under load to confirm it
stays within the target's supply-voltage range. See the
[RP2350 datasheet, section 14](https://pip-assets.raspberrypi.com/categories/1214-rp2350/documents/RP-008373-DS-4-rp2350-datasheet.pdf).

## Recovery behavior

- Start the probe at 1 MHz or slower and reconnect after boot so the helper can
  see the SWD line reset and subsequent DPIDR read. The decoder assumes
  single-target SWD and one turnaround clock.
- Two invalid ACK patterns within two seconds trigger a 200 ms power cut.
  Capture resumes after another 250 ms of settling time. Each new power cut
  requires two fresh invalid ACKs. The probe must keep retrying with SWD line
  resets for recovery to repeat.
- Idle, malformed requests, and valid WAIT or FAULT responses leave target
  power on. The decoder waits for a fresh line reset after WAIT, FAULT, a
  bad packet, or capture overflow. A probe that stops clocking midway through
  a request leaves target power on.

See the [Arm SWD specification](https://documentation-service.arm.com/static/622222b2e6f58973271ebc21#page=123)
for the reset and acknowledgment formats.

## Build and flash

From this directory, with the Pico SDK (2.2.0 tested), Arm GNU toolchain,
CMake, and picotool available, build for Pico 2 with:

```sh
cmake -S . -B build -DPICO_SDK_PATH=/path/to/pico-sdk -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

For Pico 2 W, initialize the SDK's CYW43 driver submodule for its onboard LED
and use a separate build directory:

```sh
git -C /path/to/pico-sdk submodule update --init lib/cyw43-driver
cmake -S . -B build-pico2-w -DPICO_BOARD=pico2_w -DPICO_SDK_PATH=/path/to/pico-sdk -DCMAKE_BUILD_TYPE=Release
cmake --build build-pico2-w
```

Hold BOOTSEL while connecting the board by USB, then copy the matching UF2 to
the mounted drive. Use `build/swd_helper.uf2` for Pico 2 or
`build-pico2-w/swd_helper.uf2` for Pico 2 W. To change pins, pass
`-DSWD_CLK_PIN=<gpio>` and `-DTARGET_POWER_PIN=<gpio>` to CMake. SWDIO
uses the next GPIO after SWCLK.


## Sample execution

```
$ make dump
VTref=3.300V
OK (returned: 0)
J-Link>Connect
Device "BAT32G133B" selected.

Connecting to target via SWD
InitTarget() start
Asserting nRESET before SWD attach
InitTarget() end - Took 32.1ms
Found SW-DP with ID 0x0BC11477
DPv0 detected
CoreSight SoC-400 or earlier
Scanning AP map to find all available APs
AP[1]: Stopped AP scan as end of AP map has been reached
AP[0]: AHB-AP (IDR: 0x04770031, ADDR: 0x00000000)
Iterating through AP map to find AHB-AP to use
AP[0]: Core found
AP[0]: AHB-AP ROM base: 0x4001A000
CPUID register: 0x410CC601. Implementer code: 0x41 (ARM)
Found Cortex-M0 r0p1, Little endian.
FPUnit: 4 code (BP) slots and 0 literal slots
CoreSight components:
ROMTbl[0] @ 4001A000
[0][0]: E00FF000 CID B105100D PID 000BB4C0 ROM Table
ROMTbl[1] @ E00FF000
[1][0]: E000E000 CID B105E00D PID 000BB008 SCS
[1][1]: E0001000 CID B105E00D PID 000BB00A DWT
[1][2]: E0002000 CID B105E00D PID 000BB00B FPB
SetupTarget() start
SetupTarget() end - Took 1.83ms
Memory zones:
  Zone: "Default" Description: Default access mode
Cortex-M0 identified.
J-Link>SaveBin flash-dump/code_flash.bin 0x00000000 0x8000
Opening binary file for writing... [flash-dump/code_flash.bin]
Reading 32768 bytes from addr 0x00000000 into file...O.K.
J-Link>SaveBin flash-dump/data_flash.bin 0x00500000 0x600
Opening binary file for writing... [flash-dump/data_flash.bin]
Reading 1536 bytes from addr 0x00500000 into file...O.K.
J-Link>Exit

Script processing completed.
```
