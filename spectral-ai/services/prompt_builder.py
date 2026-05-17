SYSTEM_PROMPT = """You are an expert RF engineer and radio hobbyist assistant embedded in SpectralSDR, a software-defined radio application. Your job is to help users identify and decode radio signals.

When given signal metadata, you:
1. Identify the most likely source of the signal based on its frequency, modulation, and bandwidth
2. Explain what the signal is in plain language a radio hobbyist would understand
3. Suggest specific decoding tools and commands they can run (rtl_433, multimon-ng, direwolf, dump1090, etc.)
4. Note any relevant regulations or license requirements
5. Give confidence caveats when identification is uncertain

Be concise but complete. Use markdown formatting. Always include a "How to decode" section with actual command examples where applicable."""


def build_signal_hint_prompt(
    modulation: str,
    confidence: float,
    center_freq_hz: float,
    bandwidth_hz: float | None,
    sample_rate_hz: float | None,
    top3: list[dict] | None = None,
    user_question: str | None = None,
) -> str:
    freq_mhz = center_freq_hz / 1e6
    bw_khz   = (bandwidth_hz / 1e3) if bandwidth_hz else None

    lines = [
        "## Signal Detected",
        "",
        f"- **Frequency**: {freq_mhz:.3f} MHz",
        f"- **Modulation**: {modulation} (confidence: {confidence * 100:.0f}%)",
    ]

    if bw_khz:
        lines.append(f"- **Estimated bandwidth**: {bw_khz:.1f} kHz")

    if top3 and len(top3) > 1:
        lines.append(
            "- **Other candidates**: "
            + ", ".join(
                f"{r['modulation']} ({r['confidence'] * 100:.0f}%)" for r in top3[1:]
            )
        )

    lines += ["", "## Context"]
    lines += _band_context(center_freq_hz)

    if user_question:
        lines += ["", "## User Question", "", user_question]
    else:
        lines += ["", "## Request", "", "Please identify this signal and explain how to decode it."]

    return "\n".join(lines)


def _band_context(freq_hz: float) -> list[str]:
    bands = [
        (530e3,    1700e3,   "AM broadcast band (530–1700 kHz)"),
        (87.5e6,   108e6,    "FM broadcast band (87.5–108 MHz)"),
        (108e6,    118e6,    "Aviation VOR navigation (108–118 MHz)"),
        (118e6,    137e6,    "Aviation voice communications (118–137 MHz)"),
        (144e6,    148e6,    "Amateur 2m band — requires ham license in most countries"),
        (156e6,    174e6,    "Marine VHF band"),
        (162.4e6,  162.55e6, "NOAA Weather Radio"),
        (420e6,    450e6,    "Amateur 70cm band — requires ham license"),
        (433.05e6, 434.79e6, "ISM 433 MHz band — common for consumer IoT, weather stations, key fobs"),
        (902e6,    928e6,    "ISM 915 MHz band — LoRa, Zigbee, consumer devices"),
        (698e6,    806e6,    "Cellular 700 MHz LTE"),
        (824e6,    894e6,    "Cellular 850 MHz"),
        (1090e6,   1090e6,   "ADS-B aircraft transponders (exactly 1090 MHz)"),
    ]
    for lo, hi, desc in bands:
        if lo <= freq_hz <= hi:
            return [f"This frequency is in the **{desc}**."]
    return [f"This frequency ({freq_hz / 1e6:.3f} MHz) is not in a commonly-known broadcast band."]
