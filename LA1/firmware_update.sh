#!/bin/bash
# firmware_update.sh - Build and serve firmware updates for ESP32 OTA

# Configuration
PROJECT_DIR="$(pwd)"
FIRMWARE_DIR="${PROJECT_DIR}/firmware"
SERVER_PORT=8000
# SERVER_IP="192.168.4.2"  # Should match FIRMWARE_SERVER_IP_ADDR in sketch

# Create firmware directory if it doesn't exist
mkdir -p ${FIRMWARE_DIR}

# Get current version from firmware directory or start at 2
if [ -f "${PROJECT_DIR}/version.txt" ]; then
    CURRENT_VERSION=$(cat "${PROJECT_DIR}/version.txt")
else
    CURRENT_VERSION=2
fi

# Calculate new version (increment by 1)
NEW_VERSION=$((CURRENT_VERSION + 1))
echo "Building new firmware version: ${NEW_VERSION}"

# Update the firmware version in the sketch
sed -i '' "s/int firmwareVersion = ${CURRENT_VERSION};/int firmwareVersion = ${NEW_VERSION};/" PrAndUpThing/PrAndUpThing.ino

# Build the firmware using PlatformIO
echo "Building firmware with PlatformIO..."
pio run

# Copy the firmware binary to our firmware directory with version as filename
cp .pio/build/adafruit_feather_esp32s3/firmware.bin "${FIRMWARE_DIR}/${NEW_VERSION}.bin"

# Update version.txt file
echo ${NEW_VERSION} > "${PROJECT_DIR}/version.txt"

echo "Firmware build complete."
echo "New firmware version ${NEW_VERSION} is ready for OTA updates."
echo ""
echo "Starting HTTP server on http://[::]:${SERVER_PORT}"
echo "Make sure your device is configured to use this server address"
echo "Press Ctrl+C to stop the server when done"

# Start a simple HTTP server to serve the firmware files
python3 -m http.server ${SERVER_PORT}