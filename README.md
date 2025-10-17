# Tiqiaa USB IR Driver

A cross-platform USB driver for the Tiqiaa Tview Remote device, supporting both IR signal transmission and reception on Linux and macOS.

## Features

- Cross-platform support (Linux and macOS)
- IR signal transmission with configurable frequency
- IR signal capture with callback interface
- Thread-safe operation
- Simple C API
- Example applications included

## Requirements

### Dependencies
- libusb-1.0
- CMake 3.16 or later
- GCC or Clang compiler
- pkg-config

### macOS
```bash
brew install libusb cmake pkg-config
```

### Linux (Ubuntu/Debian)
```bash
sudo apt-get install libusb-1.0-0-dev cmake pkg-config build-essential
```

### Linux (RHEL/CentOS/Fedora)
```bash
sudo yum install libusb1-devel cmake pkgconfig gcc
# or on newer systems:
sudo dnf install libusb1-devel cmake pkgconfig gcc
```

## Building

```bash
mkdir build
cd build
cmake ..
make
```

## Installation

```bash
sudo make install
```

## Usage

### Basic API

```c
#include "tiqiaa_driver.h"

// Open device
tiqiaa_device_t *device = tiqiaa_open();

// Send IR signal
tiqiaa_ir_signal_t *signal = tiqiaa_create_signal(38000, 68);
// ... add pulses to signal ...
tiqiaa_send_ir(device, signal);

// Capture IR signals
tiqiaa_start_capture(device, callback_function, user_data);
// ... capturing runs in background thread ...
tiqiaa_stop_capture(device);

// Cleanup
tiqiaa_close(device);
```

### Examples

Build and run the example applications:

```bash
# Send example (transmits a test IR signal)
./tiqiaa_send

# Capture example (receives and displays IR signals)
./tiqiaa_capture
```

## Device Permissions

### Linux
Create a udev rule to allow access to the device:

```bash
sudo cat > /etc/udev/rules.d/99-tiqiaa.rules << EOF
SUBSYSTEM=="usb", ATTR{idVendor}=="10c4", ATTR{idProduct}=="8468", MODE="0666"
EOF

sudo udevadm control --reload-rules
sudo udevadm trigger
```

### macOS
No special permissions required, but you may need to run with `sudo` depending on your system configuration.

## API Reference

### Device Management
- `tiqiaa_device_t* tiqiaa_open(void)` - Open device
- `void tiqiaa_close(tiqiaa_device_t *dev)` - Close device
- `bool tiqiaa_is_connected(tiqiaa_device_t *dev)` - Check connection

### IR Transmission
- `tiqiaa_error_t tiqiaa_send_ir(tiqiaa_device_t *dev, const tiqiaa_ir_signal_t *signal)` - Send IR signal

### IR Reception
- `tiqiaa_error_t tiqiaa_start_capture(...)` - Start capturing
- `tiqiaa_error_t tiqiaa_stop_capture(...)` - Stop capturing

### Signal Creation
- `tiqiaa_ir_signal_t* tiqiaa_create_signal(uint32_t frequency, uint32_t pulse_count)` - Create signal
- `tiqiaa_error_t tiqiaa_add_pulse(tiqiaa_ir_signal_t *signal, uint32_t duration, bool high)` - Add pulse
- `void tiqiaa_free_signal(tiqiaa_ir_signal_t *signal)` - Free signal memory

### Error Handling
- `const char* tiqiaa_error_string(tiqiaa_error_t error)` - Get error description

## Supported IR Frequencies

The driver supports the following carrier frequencies (in Hz):
38000, 37900, 37917, 36000, 40000, 39700, 35750, 36400, 36700, 37000,
37700, 38380, 38400, 38462, 38740, 39200, 42000, 43600, 44000, 33000,
33500, 34000, 34500, 35000, 40500, 41000, 41500, 42500, 43000, 45000

The driver will automatically select the closest supported frequency.

## Protocol Details

The Tiqiaa device uses a proprietary USB protocol with fragmented packet transmission. IR signals are encoded as pulse/space durations in 16µs ticks, with alternating high/low states.

## License

This driver is based on the LIRC tiqiaa driver and is released under the GPL v2 license.

## Troubleshooting

### Device not found
- Check that the device is connected and recognized by the system
- Verify USB permissions (see Device Permissions section)
- Try running with sudo

### Communication errors
- Ensure no other software is accessing the device
- Check USB cable and connection
- Try unplugging and reconnecting the device

### Build errors
- Verify all dependencies are installed
- Check that libusb development headers are available
- Ensure CMake can find pkg-config