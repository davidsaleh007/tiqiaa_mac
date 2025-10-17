#!/bin/bash

# Build script for Tiqiaa USB IR Driver
# Supports both Linux and macOS

set -e

echo "Tiqiaa USB IR Driver Build Script"
echo "=================================="

# Check for required dependencies
check_dependency() {
    if ! command -v $1 &> /dev/null; then
        echo "Error: $1 is not installed"
        echo "Please install: $2"
        exit 1
    fi
}

echo "Checking dependencies..."
check_dependency "gcc" "gcc compiler"
check_dependency "pkg-config" "pkg-config"

# Check for libusb
if ! pkg-config --exists libusb-1.0; then
    echo "Error: libusb-1.0 not found"
    if [[ "$OSTYPE" == "darwin"* ]]; then
        echo "Please install: brew install libusb"
    else
        echo "Please install: sudo apt-get install libusb-1.0-0-dev"
    fi
    exit 1
fi

echo "All dependencies found!"

# Choose build system
if [ "$1" == "cmake" ]; then
    echo "Building with CMake..."
    mkdir -p build
    cd build
    cmake ..
    make
    echo "Build complete! Binaries are in build directory."
else
    echo "Building with Makefile..."
    make clean
    make
    echo "Build complete! Binaries are in current directory."
fi

echo ""
echo "To test the driver:"
echo "  ./tiqiaa_send     - Test IR transmission"
echo "  ./tiqiaa_capture  - Test IR reception"
echo ""
echo "Make sure the Tiqiaa device is connected!"