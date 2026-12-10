# Application: STM32 Temperature Logger

Zephyr application for the Nucleo-L476RG. It samples a BME280 and a thermistor (read through an MCP3008 ADC), shows both on OLED panels, and streams the readings over the serial console.

This folder is the application repository. It is the root of a west project: the west manifest (`west.yml`) lives here, and the Zephyr tree and the MCP3008 driver are fetched into a workspace around it. The setup steps below create that workspace from this folder.

## Contents

| Path | Purpose |
|---|---|
| `src/` | Application source |
| `nucleo_l476rg.overlay` | Devicetree: buses, chip selects, sensors, panels, timer |
| `prj.conf` | Kconfig options for the firmware |
| `Kconfig`, `src/Kconfig.sample_clock` | Sample clock choice |
| `CMakeLists.txt` | Build entry point |
| `west.yml` | West manifest: Zephyr (pinned), HAL modules, and the MCP3008 driver |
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

- Linux with git, CMake, Ninja, Python 3.10 or later, and about 10 GB of free disk space
- Nucleo-L476RG with its ST-LINK
- Python environment created in the workspace, activated before running `west`

## Creating the workspace from the application root

The workspace is the folder that contains the application. Create it by cloning this repository, then let `west` fetch everything else from `west.yml`.

### 1. Clone the application

```bash
mkdir -p ~/stm32_workspace
cd ~/stm32_workspace
git clone https://github.com/<your-username>/stm32-temperature-logger.git application
cd application
```

Cloning into `application` keeps the folder name that `west` expects. If you received a zip file instead, extract it to `~/stm32_workspace/application`.

### 2. Install the tools

```bash
sudo apt update
sudo apt install --no-install-recommends git cmake ninja-build gperf ccache \
    dfu-util device-tree-compiler wget python3-dev python3-pip python3-venv \
    xz-utils file make gcc gcc-multilib openocd
```

`gcc-multilib` is needed for the host unit tests.

**Windows:** see [Windows setup](#windows-setup) below. Use the Windows steps in place of steps 1 to 4.

### 3. Create the Python environment and install west

Run this from the application root. The environment is created one level up, in the workspace.

```bash
python3 -m venv ../.venv
source ../.venv/bin/activate
pip install west
```

Activate it (`source ../.venv/bin/activate`) in every new terminal.

### 4. Initialise the workspace from the manifest

From the application root:

```bash
west init -l .
west update
pip install -r ../zephyr/scripts/requirements.txt
west zephyr-export
west sdk install
```

- `west init -l .` reads `west.yml` in this folder and makes it the workspace manifest.
- `west update` fetches Zephyr at the pinned revision, the HAL modules, and the MCP3008 driver into `../mcp3008-zephyr`.
- `west sdk install` installs the ARM toolchain that matches the pinned Zephyr.

The download is several hundred megabytes and can take a while.

After this step the workspace looks like this:

```
stm32_workspace/
├── .venv/              <- Python environment
├── application/        <- this repository (west manifest)
├── zephyr/             <- Zephyr RTOS, fetched by west
├── modules/            <- HAL modules, fetched by west
└── mcp3008-zephyr/     <- MCP3008 driver, fetched by west
```

Do not copy the driver in by hand. `west update` places it.

## Windows setup

Use this section in place of steps 1 to 4 above. The workspace layout and the commands from step 4 onward are the same. Commands are for PowerShell.

### Prerequisites

1. **Git for Windows.** Install from <https://git-scm.com/download/win>. Accept the defaults.
2. **Python 3.10 or later.** Install from <https://www.python.org/downloads/windows/>. Tick **Add python.exe to PATH** in the installer.
3. **CMake and Ninja.** Install with the Windows package manager:
   ```powershell
   winget install --id Kitware.CMake
   winget install --id Ninja-build.Ninja
   ```
   Open a new PowerShell window after installing so the new tools are on the path.
4. **Device tree compiler.** Zephyr's Windows setup installs it with the SDK. If `dtc` is not found later, follow the "Install dtc" note in the Zephyr Getting Started guide.
5. **Serial and flashing drivers.** The Nucleo's ST-LINK driver is installed by ST's STM32CubeProgrammer, or by Windows Update on most systems. Check **Device Manager → Ports (COM & LPT)** for an entry such as "STMicroelectronics STLink Virtual COM Port". Note its COM number.
6. **Flashing tool.** Install STM32CubeProgrammer from ST's website. Zephyr uses OpenOCD by default. The OpenOCD build for Zephyr is installed with the SDK. If `west flash` cannot find it, follow the Zephyr Getting Started guide for Windows.

Zephyr's own Windows guide is the reference for any step that fails: <https://docs.zephyrproject.org/latest/develop/getting_started/index.html>.

### Workspace setup

```powershell
New-Item -ItemType Directory -Force C:\stm32_workspace
cd C:\stm32_workspace
git clone https://github.com/<your-username>/stm32-temperature-logger.git application
cd application
```

Create the Python environment in the workspace and install west:

```powershell
python -m venv ..\.venv
..\.venv\Scripts\Activate.ps1
pip install west
```

If PowerShell refuses to run the activation script, allow local scripts for your user once:

```powershell
Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
```

Initialise the workspace from the manifest, then install the Zephyr SDK:

```powershell
west init -l .
west update
pip install -r ..\zephyr\scripts\requirements.txt
west zephyr-export
west sdk install
```

`west sdk install` downloads the ARM toolchain. On Windows it runs the SDK installer, and it may ask for administrator permission.

### Build and flash on Windows

From `C:\stm32_workspace`, with the environment active:

```powershell
west build -p always -b nucleo_l476rg application
west flash
```

### Serial terminal on Windows

Open the ST-LINK COM port at 115200 baud. Any terminal works. Two options:

- **PuTTY:** connection type Serial, the COM number from Device Manager, speed 115200.
- **Windows Terminal or PowerShell:** install `plink` or use the built-in `mode` and a serial monitor of your choice.

### Unit tests on Windows

The host tests use `native_sim`, which needs a 32-bit host toolchain. On Windows this is provided by the Zephyr SDK's host tools and the SDK's MinGW. If `west twister` cannot find a compiler, install the MinGW-w64 build from the Zephyr guide and retry.

```powershell
cd C:\stm32_workspace
west twister -T application\tests\unit -p native_sim --inline-logs
```

If the native_sim build is difficult on Windows, run the unit tests in WSL 2 with the Linux steps above. The firmware build and flashing can stay on Windows.

### Windows troubleshooting

| Symptom | Likely cause |
|---|---|
| `python` not recognised | Python was installed without **Add to PATH**. Reinstall, or use `py -3` in place of `python`. |
| Activation script blocked | Run the execution-policy command above. |
| `west` not recognised after activation | The environment is not active. Run the activate script again in the current window. |
| `west flash` cannot find the board | Check the ST-LINK driver and the COM entry in Device Manager. Close any terminal that has the port open. |
| Long path errors during `west update` | Enable long paths: `git config --system core.longpaths true` (run as administrator). |
| `dtc` not found | Install it as described in the prerequisites. |

## Build

From the workspace folder (the parent of `application/`), with the environment active:

```bash
cd ~/stm32_workspace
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

```bash
cd ~/stm32_workspace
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
