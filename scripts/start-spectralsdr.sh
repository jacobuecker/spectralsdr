#!/usr/bin/env bash
# SpectralSDR — Start the full stack
# Usage: ./scripts/start-spectralsdr.sh [--no-ai] [--config /path/to/config]

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

CONFIG="$PROJECT_ROOT/spectralsdr.conf"
START_AI=true

for arg in "$@"; do
    case $arg in
        --no-ai) START_AI=false ;;
        --config) shift ;;
        *) CONFIG="$arg" ;;
    esac
done

# Colors
GREEN='\033[0;32m'; CYAN='\033[0;36m'; YELLOW='\033[1;33m'; NC='\033[0m'

echo -e "${CYAN}"
cat << 'EOF'
  ____                  _             _ ____  ____  ____
 / ___| _ __   ___  ___| |_ _ __ __ _| / ___||  _ \|  _ \
 \___ \| '_ \ / _ \/ __| __| '__/ _` | \___ \| | | | |_) |
  ___) | |_) |  __/ (__| |_| | | (_| | |___) | |_| |  _ <
 |____/| .__/ \___|\___|\__|_|  \__,_|_|____/|____/|_| \_\
       |_|                                           v1.0.0
EOF
echo -e "${NC}"

# Platform-specific hardware checks
if [[ "$(uname)" == "Linux" ]]; then
    if [ ! -f /etc/udev/rules.d/20-rtlsdr.rules ]; then
        echo -e "${YELLOW}[WARN] RTL-SDR udev rule not found. You may need to run spectrald as root.${NC}"
        echo -e "${YELLOW}       See README.md for udev setup instructions.${NC}"
    fi
    if command -v lsusb &>/dev/null && ! lsusb 2>/dev/null | grep -q "0bda:2838"; then
        echo -e "${YELLOW}[WARN] Nooelec RTL-SDR not detected on USB. Check the connection.${NC}"
    fi
fi

AI_PID=""

# Start spectral-ai sidecar
if [ "$START_AI" = true ]; then
    AI_DIR="$PROJECT_ROOT/spectral-ai"
    if [ ! -f "$AI_DIR/models/modulation_cnn.pth" ]; then
        echo -e "${YELLOW}[WARN] AI model weights not found. Classification will use random weights.${NC}"
        echo -e "${YELLOW}       Run: cd spectral-ai && python -m services.download_model${NC}"
    fi

    echo -e "${GREEN}[INFO] Starting spectral-ai on port 8080...${NC}"
    cd "$AI_DIR"
    UVICORN="uvicorn"
    if [ -f "$AI_DIR/.venv/bin/uvicorn" ]; then
        UVICORN="$AI_DIR/.venv/bin/uvicorn"
    fi
    "$UVICORN" main:app --host 127.0.0.1 --port 8080 --log-level warning &
    AI_PID=$!
    sleep 2

    if ! kill -0 "$AI_PID" 2>/dev/null; then
        echo -e "${YELLOW}[WARN] spectral-ai failed to start. Continuing without AI features.${NC}"
        START_AI=false
        AI_PID=""
    else
        echo -e "${GREEN}[INFO] spectral-ai running (PID $AI_PID)${NC}"
    fi
else
    echo -e "${YELLOW}[INFO] AI features disabled (--no-ai). Starting spectrald only.${NC}"
fi

cd "$PROJECT_ROOT"

# Start spectrald
BACKEND_DIR="$PROJECT_ROOT/backend/build"
if [ ! -f "$BACKEND_DIR/spectrald" ]; then
    echo "[ERROR] spectrald binary not found at $BACKEND_DIR/spectrald"
    echo "        Run: cd backend && mkdir -p build && cd build && cmake .. && make"
    exit 1
fi

echo -e "${GREEN}[INFO] Starting spectrald...${NC}"
"$BACKEND_DIR/spectrald" --config "$CONFIG" &
SPECTRALD_PID=$!
sleep 1

if ! kill -0 "$SPECTRALD_PID" 2>/dev/null; then
    echo "[ERROR] spectrald failed to start."
    [ -n "$AI_PID" ] && kill "$AI_PID" 2>/dev/null || true
    exit 1
fi

echo -e "${GREEN}[INFO] spectrald running (PID $SPECTRALD_PID)${NC}"
echo -e "${CYAN}[INFO] SpectralSDR is ready. Open http://localhost:7373 in your browser.${NC}"
echo ""
echo "  Press Ctrl+C to stop all services."
echo ""

# Trap Ctrl+C and clean up
cleanup() {
    echo ""
    echo -e "${CYAN}[INFO] Shutting down SpectralSDR...${NC}"
    kill "$SPECTRALD_PID" 2>/dev/null || true
    [ -n "$AI_PID" ] && kill "$AI_PID" 2>/dev/null || true
    wait 2>/dev/null || true
    echo -e "${GREEN}[INFO] Shutdown complete.${NC}"
}
trap cleanup INT TERM

wait "$SPECTRALD_PID" || true
cleanup
