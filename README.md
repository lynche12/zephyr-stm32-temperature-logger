# STM32 Temperature Logger

Zephyr application for the Nucleo-L476RG. It samples a BME280 and a thermistor (read through an MCP3008 ADC), shows both on two OLED panels, and streams readings over the serial console.

## Source layout

| File | Role |
|---|---|
| `main.c` | Stub `main()`; threads start via `K_THREAD_DEFINE` |
| `thread_sensor.c` | Sensor thread (prio 5): initialises the BME280, reads both sensors on each tick, pushes samples to two queues |
| `thread_console.c` | Console thread (prio 6): prints the `T:` stream and defines the `sample` shell commands |
| `thread_display.c` | Display thread (prio 7): renders each sample on both panels |
| `sample_clock.c/.h` | Periodic ticks from TIM6 (`counter6`) |
| `sensor_bme280.c/.h` | BME280 via the Zephyr sensor API |
| `sensor_thermistor.c/.h` | Thermistor via MCP3008 channel 5, beta-equation conversion |
| `display.c/.h` | Panel hardware: CFB text and trace framebuffer |
| `display_logic.c/.h` | Pure logic (averaging, text, trace data); host-tested |
| `app.h` | Shared `struct sample`, queues, formatting |
| `power_oled.c` | `SYS_INIT` that sequences the OLED power rails |
| `nucleo_l476rg.overlay` | Devicetree: buses, chip selects, sensors, panels, timer |
| `prj.conf` | Kconfig options |
| `west.yml` | West manifest (Zephyr, HAL modules, MCP3008 driver) |
| `tests/unit/` | Host unit tests (ZTest, `native_sim`) |

## Setup

Requires Linux, Python 3.10+, and about 10 GB of disk space.

```bash
mkdir -p ~/stm32_workspace && cd ~/stm32_workspace
git clone <repo-url> application
cd application

sudo apt install --no-install-recommends git cmake ninja-build gperf ccache \
    dfu-util device-tree-compiler wget python3-dev python3-pip python3-venv \
    xz-utils file make gcc gcc-multilib openocd

python3 -m venv ../.venv && source ../.venv/bin/activate
pip install west
west init -l .
west update
pip install -r ../zephyr/scripts/requirements.txt
west zephyr-export
west sdk install
```

Activate the environment (`source ../.venv/bin/activate`) in each new terminal.

## Windows setup

Use this section in place of the Linux setup. The workspace layout and commands after `west init` are the same. Commands are for PowerShell.

### Prerequisites

1. **Git for Windows.** Install from <https://git-scm.com/download/win>. Accept the defaults.
2. **Python 3.10 or later.** Install from <https://www.python.org/downloads/windows/>. Tick **Add python.exe to PATH**.
3. **CMake and Ninja:**
   ```powershell
   winget install --id Kitware.CMake
   winget install --id Ninja-build.Ninja
   ```
   Open a new PowerShell window afterwards so the tools are on the path.
4. **Device tree compiler.** Installed with the Zephyr SDK. If `dtc` is not found, follow the "Install dtc" note in the Zephyr Getting Started guide.
5. **ST-LINK driver.** Installed with STM32CubeIDE or by Windows Update. Check **Device Manager → Ports (COM & LPT)** for "STMicroelectronics STLink Virtual COM Port" and note its COM number.
6. **Flashing.** Uses OpenOCD, which the Zephyr SDK provides. No separate programmer is needed.

Zephyr's Windows guide is the reference for any failing step: <https://docs.zephyrproject.org/latest/develop/getting_started/index.html>.

### Workspace setup

```powershell
New-Item -ItemType Directory -Force C:\stm32_workspace
cd C:\stm32_workspace
git clone <repo-url> application
cd application

python -m venv ..\.venv
..\.venv\Scripts\Activate.ps1
pip install west
```

If PowerShell blocks the activation script, run once:

```powershell
Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
```

Then initialise the workspace:

```powershell
west init -l .
west update
pip install -r ..\zephyr\scripts\requirements.txt
west zephyr-export
west sdk install
```

`west sdk install` may ask for administrator permission.

### Build, flash and serial on Windows

From `C:\stm32_workspace` with the environment active:

```powershell
west build -p always -b nucleo_l476rg application
west flash
```

Open the ST-LINK COM port at 115200 baud in PuTTY (connection type Serial) or any serial terminal.

### Unit tests on Windows

```powershell
cd C:\stm32_workspace
west twister -T application\tests\unit -p native_sim --inline-logs
```

If `native_sim` cannot find a compiler, install the MinGW-w64 build from the Zephyr guide, or run the tests in WSL 2.

## Build and flash (Linux)

From the workspace folder (parent of `application/`):

```bash
west build -p always -b nucleo_l476rg application
west flash
```

## Wiring

Pins are defined in `nucleo_l476rg.overlay`.

| Device | Signal | Nucleo pin |
|---|---|---|
| I2C1 (text OLED, BME280) | SCL / SDA | PB6 / PB7 |
| SPI2 (trace OLED, MCP3008) | SCK / MISO / MOSI | PB10 / PC2 / PC3 |
| Trace OLED | CS / D/C / RESET | PB11 / PB2 / PB1 |
| MCP3008 | CS | PC9 |
| OLED power | VBATC / VDDC | PB0 / PC5 |

- Text OLED: SSD1306 128×64, I2C `0x3C`
- BME280: I2C `0x76`
- Trace OLED: SSD1306 128×32, SPI2
- Thermistor divider: 3.3 V → 10 kΩ → junction → NTC → GND. Junction goes to MCP3008 CH5.

## Running

Open the ST-LINK serial port at 115200 baud (usually `/dev/ttyACM0` on Linux):

```bash
picocom -b 115200 /dev/ttyACM0
```

| Command | Effect |
|---|---|
| `sample start` | 1 Hz, continuous |
| `sample start 5` | 5 Hz, continuous |
| `sample start 5 10` | 5 Hz, 10 samples, then stop |
| `sample stop` | Stop sampling |

Rate is 1 to 10 Hz. Ctrl-C or `q` stops a continuous run.

Each sample prints:

```
T: 12345
ADC: 23.10
BME: 23.31
```

`T:` is milliseconds since boot. `nan` means the read failed.

- **Text OLED:** ADC, BME and average values. `--` means no valid reading.
- **Trace OLED:** thermistor reading, one column per sample, newest on the right. Range is 18 to 32 °C; values outside clip to the edge.

## Tests

```bash
cd ~/stm32_workspace
west twister -T application/tests/unit -p native_sim --inline-logs
```

Expect 9 of 9 passing. Covers display logic only.
