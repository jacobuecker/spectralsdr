export const FFT_SIZE = 2048;

/**
 * Parse a binary WebSocket ArrayBuffer into an FFT frame object.
 * Returns null if the frame is invalid (wrong magic, wrong size).
 *
 * Frame layout (little-endian):
 *   0   char[4]  Magic "SPEC"
 *   4   uint32   Sequence number
 *   8   float64  Center frequency (Hz)
 *   16  float64  Sample rate (Hz)
 *   24  uint32   Bin count
 *   28  float32  Magnitude values (dBFS) × binCount
 */
export function parseFrame(buffer) {
    if (buffer.byteLength < 28) return null;

    const view = new DataView(buffer);

    const magic = String.fromCharCode(
        view.getUint8(0), view.getUint8(1),
        view.getUint8(2), view.getUint8(3)
    );
    if (magic !== 'SPEC') return null;

    const seq        = view.getUint32(4,  true);
    const centerFreq = view.getFloat64(8,  true);
    const sampleRate = view.getFloat64(16, true);
    const binCount   = view.getUint32(24, true);

    if (buffer.byteLength < 28 + binCount * 4) return null;

    // Zero-copy view into the magnitude data
    const bins = new Float32Array(buffer, 28, binCount);

    return { seq, centerFreq, sampleRate, binCount, bins };
}

/**
 * Return the frequency in Hz for a given bin index.
 */
export function binToFreq(binIndex, centerFreq, sampleRate, fftSize) {
    return centerFreq + (binIndex / fftSize - 0.5) * sampleRate;
}

/**
 * Format a frequency in Hz as a human-readable string.
 *   100000000 → "100.000 MHz"
 *   145500000 → "145.500 MHz"
 */
export function formatFreq(hz) {
    if (hz >= 1e9)  return (hz / 1e9).toFixed(3) + ' GHz';
    if (hz >= 1e6)  return (hz / 1e6).toFixed(3) + ' MHz';
    if (hz >= 1e3)  return (hz / 1e3).toFixed(3) + ' kHz';
    return hz.toFixed(0) + ' Hz';
}
