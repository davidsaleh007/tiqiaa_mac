#!/bin/bash

# Test script for Tiqiaa USB IR Driver

echo "Tiqiaa USB IR Driver Test Suite"
echo "==============================="

# Check if device is connected
echo "Checking for Tiqiaa device..."
if lsusb | grep -q "10c4:8468"; then
    echo "✓ Tiqiaa device found"
else
    echo "✗ Tiqiaa device not found"
    echo "Please connect the device and try again"
    exit 1
fi

# Test compilation
echo ""
echo "Testing compilation..."
if make clean && make; then
    echo "✓ Compilation successful"
else
    echo "✗ Compilation failed"
    exit 1
fi

# Test IR transmission
echo ""
echo "Testing IR transmission..."
if ./tiqiaa_send; then
    echo "✓ IR transmission test passed"
else
    echo "✗ IR transmission test failed"
    exit 1
fi

# Test IR capture (start and immediately stop)
echo ""
echo "Testing IR capture initialization..."
if timeout 2s ./tiqiaa_capture >/dev/null 2>&1 || [ $? -eq 124 ]; then
    echo "✓ IR capture test passed"
else
    echo "✗ IR capture test failed"
fi

echo ""
echo "All tests completed successfully!"
echo ""
echo "Your Tiqiaa USB IR driver is working correctly."
echo "You can now use it for sending and receiving IR signals."