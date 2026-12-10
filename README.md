# Application: STM32 Temperature Logger

Zephyr application for the Nucleo-L476RG. It samples a BME280 and a thermistor (read through an MCP3008 ADC), shows both on OLED panels, and streams the readings over the serial console.

This folder holds the application only. It needs the Zephyr workspace and the `mcp3008-zephyr` driver module next to it. See the workspace setup in the top-level README.

## Contents

| Path | Purpose |
|---|---|
| `src/` | Application source |
| `nucleo_l476rg.overlay` | Devicetree: buses, chip selects, sensors, panels, timer |
| `prj.conf` | Kconfig options for the firmware |
| `Kconfig`, `src/Kconfig.sample_clock` | Sample clock choice |
| `CMakeLists.txt` | Build entry point; adds `../mcp3008-zephyr` as an extra module |
| `west.yml` | Zephyr manifest used by `west init -l application` |
| `tests/unit/` | Host unit tests (ZTest, `native_sim`) |

## Source layout

| File | Role |
|---|---|
| `main.c` | Initialises the BME280 and returns; threads start themselves |
| `thread_sensor.c` | Sensor thread (priority 5): reads both sensors on each tick and pushes samples to two queues |
| `thread_console.c` | Console thread (priority 6): prints the `T:` stream. Also defines the `sample` shell commands |
| `thread_display.c` | Display thread (priority 7): renders each sample on both panels |
| `sample_clock.h` | Interface for the sample clock, used by the sensor and shell |
| `sample_clock_ktimer.c` | Default clock, based on a kernel `k_timer` |
| `sample_clock_counter.c` | Alternative clock, based on the dedicated `TIM6` counter. Not working yet |
| `sensor_bme280.c/.h` | BME280 read through the Zephyr sensor API |
| `sensor_thermistor.c/.h` | Thermistor read through the MCP3008 ADC, converted with the beta equation |
| `display.c/.h` | Hardware side of the displays: CFB text and `display_write()` for the trace |
| `display_logic.c/.h` | Pure logic: averaging, text lines, trace framebuffer. No device headers, so it is host-tested |
| `app.h` | Shared `struct sample`, the two queue declarations, and integer formatting |
| `power_oled.c` | `SYS_INIT` that sequences the OLED power rails before the drivers start |

## Requirements

- Zephyr workspace set up as described in the top-level README (`west init -l application`, `west update`, `west zephyr-export`, `west sdk install`)
- Nucleo-L476RG with its ST-LINK
- Python environment from the workspace, activated before running `west`

## Build

From the workspace root, with the environment active:

```bash
west build -p always -b nucleo_l476rg application
```

The build must finish with no warnings. The default build uses about 90 KB of flash and 22 KB of RAM.

To build the alternative sample clock:

```bash
west build -p always -b nucleo_l476rg application -- -DCONFIG_SAMPLE_CLOCK_COUNTER=y
```

This variant is **not working yet**. On hardware it produces a single sample instead of a continuous stream. Use the default build.

## Flash

```bash
west flash
```

Flashing goes through the on-board ST-LINK and OpenOCD. If the board is not found, check the USB cable and that your user is in the `dialout` group.

## Wiring

Pin assignments are defined in `nucleo_l476rg.overlay`. Changing wiring means changing the overlay as well.

| Device | Signal | Nucleo pin |
|---|---|---|
| I2C1 (text OLED, BME280) | SCL / SDA | PB6 / PB7 |
| SPI2 (trace OLED, MCP3008) | SCK / MISO / MOSI | PB10 / PC2 / PC3 |
| Trace OLED | CS / D/C / RESET | PB11 / PB2 / PB1 |
| MCP3008 | CS | PC9 |
| OLED power switching | VBATC / VDDC | PB0 / PC5 |

Devices and addresses:

- Text OLED: SSD1306 128×64 on I2C at `0x3C`
- BME280 on I2C at `0x76`
- Trace OLED: SSD1306 128×32 on SPI2, chip select PB11
- MCP3008 on SPI2, chip select PC9

**Thermistor divider.** The conversion assumes:

```
3.3 V -> 10 kΩ fixed resistor -> junction -> NTC thermistor -> GND
```

The junction goes to MCP3008 **channel 5** (CH5). This arrangement is assumed in software and has not been confirmed on the board. If the thermistor and the fixed resistor are swapped, the temperature moves in the wrong direction. See "Checking the thermistor" below.

## Running

Open the ST-LINK virtual serial port at **115200 baud**. On Linux this is usually `/dev/ttyACM0`:

```bash
picocom -b 115200 /dev/ttyACM0
```

### Commands

| Command | Effect |
|---|---|
| `sample start` | Sample once per second, continuously |
| `sample start 5` | Sample five times per second, continuously |
| `sample start 5 10` | Sample five times per second, ten samples, then stop |
| `sample stop` | Stop sampling |

The rate is 1 to 10 Hz. A continuous run stops on Ctrl-C or the `q` key.

### Serial output

Each sample prints one block:

```
T: 12345
ADC: 23.10
BME: 23.31
```

- `T:` is the time in milliseconds since boot.
- `ADC:` is the thermistor reading in °C. `nan` means the read failed.
- `BME:` is the BME280 reading in °C. `nan` means the read failed.

Typed characters and output share one UART, so they can mix during a continuous run. A counted run avoids this.

### OLED panels

- **Text OLED:** `ADC`, `BME` and `Avg` values. `--` means no valid reading. `Avg` is the mean of the two sensors, or whichever one is valid.
- **Trace OLED:** the thermistor reading as a line, one column per sample, newest on the right. The fixed range is 18 to 32 °C. Values outside it are drawn at the top or bottom edge with no marker.

## Checking the thermistor

1. Run `sample start 2`.
2. Warm the thermistor between your fingers, keeping your hand away from the BME280.
3. Watch `ADC:`.
   - Rises: the wiring matches the software.
   - Falls: the thermistor and fixed resistor are swapped. Swap them back or change the conversion.
   - No change: check the CH5 connection and the MCP3008 power and reference.

Once the thermistor responds correctly, `ADC:` and `BME:` should agree within about 1 °C when both sensors are in the same air.

## Tests

### Unit tests (host, no hardware)

From the workspace root:

```bash
west twister -T application/tests/unit -p native_sim --inline-logs
```

Expected result: 9 of 9 test cases pass. These cover the display logic only, not the sensors, timer or threads. Twister writes reports to `twister-out/`; delete that folder if you do not need them.

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| Build cannot find `mcp3008-zephyr` | The folder is not beside `application/` in the workspace. |
| `ADC:` always `nan` | MCP3008 wiring, or the thermistor is open or shorted. |
| `BME:` always `nan` | I2C wiring, address `0x76`, or power to the BME280. |
| Trace OLED blank | SPI2 wiring, or chip select PB11. |
| Text OLED blank | I2C wiring, or address `0x3C`. |
| Only one sample from the counter build | Known defect. Use the default build. |

## Known limitations

- The thermistor conversion assumes the divider arrangement above. Its sign has not been confirmed on the board.
- Output and typed input share one UART and can interleave.
- The trace range is fixed, so out-of-range readings clip to the edge without a marker.
- The counter-based sample clock is not working.
- Timestamps are taken after the sensor reads, with 1 ms resolution.
