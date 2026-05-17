/**
 * Detect signal peaks in an FFT magnitude array.
 *
 * @param {Float32Array} bins        - FFT magnitude values in dBFS
 * @param {number}       threshold   - minimum dBFS to consider a peak (e.g. -80)
 * @param {number}       minSpacing  - minimum bin separation between peaks (e.g. 20)
 * @returns {Array<{binIndex: number, magnitude: number}>}
 */
export function detectPeaks(bins, threshold = -80, minSpacing = 20) {
    const peaks = [];
    const n = bins.length;
    const half = Math.floor(minSpacing / 2);

    for (let i = minSpacing; i < n - minSpacing; i++) {
        if (bins[i] < threshold) continue;

        let isMax = true;
        for (let j = i - half; j <= i + half; j++) {
            if (j !== i && bins[j] >= bins[i]) { isMax = false; break; }
        }
        if (!isMax) continue;

        if (peaks.length > 0 && i - peaks[peaks.length - 1].binIndex < minSpacing) {
            if (bins[i] > peaks[peaks.length - 1].magnitude) {
                peaks[peaks.length - 1] = { binIndex: i, magnitude: bins[i] };
            }
            continue;
        }

        peaks.push({ binIndex: i, magnitude: bins[i] });
    }

    return peaks.sort((a, b) => b.magnitude - a.magnitude).slice(0, 8);
}

/**
 * Estimate signal bandwidth by measuring the width of a peak at -6 dB below its apex.
 * Returns bandwidth in bins.
 */
export function estimateBandwidthBins(bins, peakBinIndex) {
    const apex = bins[peakBinIndex];
    const threshold = apex - 6.0;
    let lo = peakBinIndex, hi = peakBinIndex;
    while (lo > 0 && bins[lo] >= threshold) lo--;
    while (hi < bins.length - 1 && bins[hi] >= threshold) hi++;
    return Math.max(1, hi - lo);
}
