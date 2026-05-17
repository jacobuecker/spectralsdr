# SpectralSDR

```
  ____                  _             _ ____  ____  ____
 / ___| _ __   ___  ___| |_ _ __ __ _| / ___||  _ \|  _ \
 \___ \| '_ \ / _ \/ __| __| '__/ _` | \___ \| | | | |_) |
  ___) | |_) |  __/ (__| |_| | | (_| | |___) | |_| |  _ <
 |____/| .__/ \___|\___|\__|_|  \__,_|_|____/|____/|_| \_\
       |_|                                           v1.0.0
```

**Real-time software-defined radio with AI-powered signal classification.**

![v1.0.0](https://img.shields.io/badge/version-1.0.0-00e5cc)
![Linux](https://img.shields.io/badge/platform-Linux-informational)
![macOS](https://img.shields.io/badge/platform-macOS-informational)
![MIT License](https://img.shields.io/badge/license-MIT-green)

---

## What is SpectralSDR?

SpectralSDR is a browser-based software-defined radio application with real-time AI/ML signal analysis. Connect a Nooelec RTL-SDR or any SoapySDR-compatible device and instantly get a live waterfall display, automatic modulation classification, anomaly detection, and LLM-assisted signal identification — all in a web browser.

A C++ daemon (`spectrald`) handles USB hardware I/O and the DSP pipeline, streaming FFT frames over WebSocket while also serving the compiled web frontend. A Python FastAPI sidecar (`spectral-ai`) runs the CNN classifier, anomaly detector, and LLM hint generation. The Svelte frontend renders a GPU-accelerated waterfall and full tuning controls.

Because the frontend is served by `spectrald` over HTTP, Windows users, tablets, and phones can connect to a remote SpectralSDR instance at `http://<server-ip>:7373` with no installation required.

![SpectralSDR Screenshot](docs/screenshot.png)

---

## Features

- **Real-time WebGL waterfall and spectrum display** — GPU-accelerated, 60 fps
- **AI-powered automatic modulation classification** — RadioML 2018 CNN (~85% accuracy at high SNR)
- **Rolling anomaly detection** with live event feed
- **LLM-assisted signal hints** via Ollama (local) or Claude API
- **Click-to-tune**, scroll wheel, and full keyboard shortcut set
- **Band plan overlay** — FM, aviation, amateur, ISM, and marine allocations
- **Signal log** with CSV and JSON export
- **Persistent bookmarks** stored via the sidecar REST API
- **Remote browser client mode** — works on Windows, tablets, and phones with no installation
- **Auto-reconnect** — spectrald detects USB device re-plug within 15 seconds

---

## Architecture

```
┌─────────────────────────────────────┐
│     Hardware (Nooelec RTL-SDR v5)  │
└──────────────┬──────────────────────┘
               │ SoapySDR
┌──────────────▼──────────────────────┐
│         spectrald (C++)             │
│   DSP pipeline · WebSocket server  │
│   HTTP static file server (7373)   │
└──────┬───────────────┬──────────────┘
       │ WebSocket     │ HTTP
┌──────▼──────┐ ┌──────▼──────────────┐
│   Browser   │ │   spectral-ai       │
│  (Svelte)   │ │   (Python/FastAPI)  │
│  Waterfall  │ │   Classifier        │
│  AI Panel   │ │   Anomaly detector  │
│  Controls   │ │   LLM hints         │
└─────────────┘ └──────┬──────────────┘
                       │
               ┌───────▼───────┐
               │ Ollama / Claude│
               └───────────────┘
```

---

## Platform Support

| Platform | Backend | Frontend | Notes |
|---|---|---|---|
| Linux (Fedora) | ✅ Native | ✅ Local | Primary target |
| macOS | ✅ Native | ✅ Local | Homebrew deps |
| Windows | ❌ | ✅ Remote client | Browser only, no installation |
| iPad / Tablet | ❌ | ✅ Remote client | Browser only |
| Raspberry Pi | ✅ Native | ✅ Served | Headless server mode |

---

## Quick Start (Fedora)

```bash
# 1. Install dependencies
sudo dnf install libwebsockets-devel soapysdr-devel SoapyRTLSDR fftw-devel \
                 cmake gcc-c++ libcurl-devel nodejs npm

# 2. Install Ollama and pull a model
curl -fsSL https://ollama.com/install.sh | sh
ollama pull mistral

# 3. Clone the repository
git clone https://github.com/yourusername/spectralsdr
cd spectralsdr

# 4. Build the backend (also builds the Svelte frontend via CMake)
cd backend && mkdir -p build && cd build && cmake .. && make -j$(nproc)
cd ../../..

# 5. Install Python sidecar dependencies and download model weights
cd spectral-ai
pip install -r requirements.txt
python -m services.download_model
cd ..

# 6. Copy and configure
cp spectralsdr.conf.example spectralsdr.conf
# Edit spectralsdr.conf to set your center frequency, gain, etc.

# 7. Set up udev rule for RTL-SDR (run once, requires sudo)
sudo cp packaging/udev/20-rtlsdr.rules /etc/udev/rules.d/
sudo udevadm control --reload-rules && sudo udevadm trigger
sudo usermod -aG plugdev "$USER"   # log out and back in after this

# 8. Start everything
./scripts/start-spectralsdr.sh

# 9. Open your browser
#    http://localhost:7373
```

---

## Quick Start (macOS)

```bash
# 1. Install dependencies
brew install libwebsockets soapysdr fftw cmake curl node

# 2. Install Ollama
brew install ollama
ollama pull mistral

# 3. Clone and build
git clone https://github.com/yourusername/spectralsdr
cd spectralsdr
cd backend && mkdir -p build && cd build && cmake .. && make -j$(sysctl -n hw.logicalcpu)
cd ../../..

# 4. Install Python sidecar
cd spectral-ai
pip3 install -r requirements.txt
python3 -m services.download_model
cd ..

# 5. Configure and start
cp spectralsdr.conf.example spectralsdr.conf
./scripts/start-spectralsdr.sh

# Open http://localhost:7373
```

---

## Configuration Reference

Copy `spectralsdr.conf.example` to `spectralsdr.conf` and edit as needed.

| Field | Default | Description |
|---|---|---|
| `device` | `driver=rtlsdr` | SoapySDR device string |
| `sample_rate` | `2400000` | Sample rate in Hz (2.4 MS/s is stable max for RTL-SDR v5) |
| `center_frequency` | `100000000` | Center frequency in Hz (100.0 MHz = FM broadcast) |
| `host` | `0.0.0.0` | Bind address; use `127.0.0.1` for local-only |
| `websocket_port` | `7373` | Port for both HTTP and WebSocket |
| `ai_sidecar_url` | `http://localhost:8080` | URL of the spectral-ai sidecar |
| `llm_backend` | `ollama` | `ollama` or `claude` |
| `ollama_url` | `http://localhost:11434` | Ollama API base URL |
| `claude_api_key` | *(empty)* | Anthropic API key (used when `llm_backend = claude`) |
| `frontend_path` | *(auto)* | Absolute path to `frontend/dist/`; auto-detected if unset |

---

## Running as a Service (Linux)

Install the included systemd service files (template units, instantiated per user):

```bash
# Install service files
sudo cp packaging/systemd/spectrald.service    /etc/systemd/system/spectrald@.service
sudo cp packaging/systemd/spectral-ai.service  /etc/systemd/system/spectral-ai@.service

# Install binaries and config (adjust paths as needed)
sudo cp backend/build/spectrald /usr/local/bin/spectrald
sudo mkdir -p /etc/spectralsdr
sudo cp spectralsdr.conf /etc/spectralsdr/spectralsdr.conf

# Enable and start
sudo systemctl daemon-reload
sudo systemctl enable --now spectrald@$USER
sudo systemctl enable --now spectral-ai@$USER

# Check status
sudo systemctl status spectrald@$USER
journalctl -u spectrald@$USER -f
```

The `%i` in the service files expands to the username after the `@` — so `spectrald@alice` runs as user `alice`.

---

## AI Model Training

The CNN classifier uses the [RadioML 2018.01A dataset](https://www.deepsig.ai/datasets). Pre-trained weights are downloaded by `python -m services.download_model`.

To retrain on your own data:

```bash
cd spectral-ai
python -m services.train --dataset /path/to/radioml2018
```

Expected accuracy: ~85% at SNR ≥ 10 dB on RadioML 2018.01A (11 modulation classes).

---

## Remote Client Mode

Any device with a browser can connect to a SpectralSDR server — no native software required.

**On the server:**
1. Set `host = 0.0.0.0` in `spectralsdr.conf`
2. Start SpectralSDR normally: `./scripts/start-spectralsdr.sh`

**On the client (Windows, tablet, phone):**
1. Open `http://<server-ip>:7373` in a browser
2. In the Connection Settings panel, the WebSocket host/port will be pre-filled

---

## Startup Script Options

```bash
./scripts/start-spectralsdr.sh               # Start both spectrald and spectral-ai
./scripts/start-spectralsdr.sh --no-ai       # Start spectrald only (no Python sidecar)
./scripts/start-spectralsdr.sh --config /path/to/spectralsdr.conf
```

Press `Ctrl+C` to cleanly shut down all services.

---

## Keyboard Shortcuts

| Key | Action |
|---|---|
| `↑` / `↓` | Tune ±1 step |
| `PgUp` / `PgDn` | Tune ±10 steps |
| `[` / `]` | Decrease / increase step size |
| `B` | Toggle band plan overlay |
| `S` | Save bookmark at current frequency |
| `Esc` | Dismiss dialogs / focus display |
| `?` | Show / hide keyboard shortcut reference |
| Click spectrum | Tune to frequency under cursor |
| Scroll spectrum | Tune ±1 step |
| Digit scroll | Increment / decrement that frequency digit |

---

## Troubleshooting

**RTL-SDR not detected**
- Check `lsusb` for `0bda:2838`; if missing, reseat the USB device
- Verify the udev rule is installed: `ls /etc/udev/rules.d/20-rtlsdr.rules`
- Ensure your user is in the `plugdev` group: `groups $USER`
- Check USB power — some USB hubs don't supply enough current

**spectral-ai won't start**
- Python 3.9+ is required: `python3 --version`
- Reinstall dependencies: `pip install -r spectral-ai/requirements.txt`
- Check port availability: `ss -tlnp | grep 8080`

**LLM hints are slow**
- Ollama running on CPU is expected to take 10–60 s per hint depending on model size
- Try a smaller model: `ollama pull phi3`
- Or switch to Claude API: set `llm_backend = claude` and `claude_api_key = sk-...`

**Browser can't connect / blank page**
- Confirm spectrald is running: `ps aux | grep spectrald`
- Check the firewall: `sudo firewall-cmd --add-port=7373/tcp` (Fedora)
- For remote clients, ensure `host = 0.0.0.0` in the config

**Device disconnected banner won't go away**
- spectrald retries automatically every 5 seconds (up to 5 times), then polls every 10 s
- Re-plug the USB device — the banner disappears within ~15 s of successful reconnect
- Check `journalctl -u spectrald@$USER` for error details

---

## License

MIT — see [LICENSE](LICENSE).
