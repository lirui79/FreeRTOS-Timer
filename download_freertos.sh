#!/bin/bash
# ============================================================================
# download_freertos.sh - Download FreeRTOS-Kernel v11.3.0
# ============================================================================

set -e

FREERTOS_DIR="FreeRTOS-Kernel"
FREERTOS_VERSION="V11.3.0"
FREERTOS_URL="https://github.com/FreeRTOS/FreeRTOS-Kernel.git"

echo "============================================"
echo " Downloading FreeRTOS-Kernel ${FREERTOS_VERSION}"
echo "============================================"

if [ -d "$FREERTOS_DIR" ]; then
    echo "[INFO] '$FREERTOS_DIR' already exists."
    echo "[INFO] Checking version..."
    cd "$FREERTOS_DIR"
    CURRENT_TAG=$(git describe --tags --exact-match 2>/dev/null || echo "unknown")
    if [ "$CURRENT_TAG" = "$FREERTOS_VERSION" ]; then
        echo "[OK] Already at version $FREERTOS_VERSION."
        cd ..
        exit 0
    else
        echo "[INFO] Current: $CURRENT_TAG, target: $FREERTOS_VERSION"
        echo "[INFO] Updating..."
        git fetch --tags
        git checkout "$FREERTOS_VERSION"
        cd ..
        echo "[OK] Updated to $FREERTOS_VERSION."
        exit 0
    fi
fi

echo "[INFO] Cloning FreeRTOS-Kernel ${FREERTOS_VERSION}..."
git clone "$FREERTOS_URL" --branch "$FREERTOS_VERSION" --depth 1 "$FREERTOS_DIR"

echo ""
echo "============================================"
echo " FreeRTOS-Kernel ${FREERTOS_VERSION} ready!"
echo "============================================"
echo ""
echo "Next steps:"
echo "  1. Install toolchain: aarch64-none-elf-gcc"
echo "  2. Build: make all"
echo "  3. Run:   make run"
