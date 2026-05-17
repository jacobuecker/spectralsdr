import { writable, get } from 'svelte/store';
import { detectPeaks, estimateBandwidthBins } from '../utils/peakDetector.js';
import { binToFreq } from '../utils/frameParser.js';

// ── Detection settings ──────────────────────────────────────────
export const peakThreshold  = writable(-80);   // dBFS
export const peakMinSpacing = writable(20);    // bins

// ── Active signals ─────────────────────────────────────────────
// Map from freqHz (rounded to nearest 1 kHz) → SignalRecord
export const activeSignals = writable(new Map());

// ── Selected signal (for popover) ─────────────────────────────
// null | { signal: SignalRecord, screenX: number, screenY: number }
export const selectedSignal = writable(null);

// ── Waterfall row counter (set by Waterfall.svelte on each row upload) ───
export const waterfallRow = writable(0);

const SIGNAL_TIMEOUT_MS = 5000;
const TRAIL_MAX_ROWS    = 512;

/**
 * Called by SpectrumOverlay on each new FFT frame.
 */
export function processFftFrame(frame) {
    const threshold  = get(peakThreshold);
    const minSpacing = get(peakMinSpacing);
    const peaks = detectPeaks(frame.bins, threshold, minSpacing);
    const now   = Date.now();
    const row   = get(waterfallRow);

    activeSignals.update(signals => {
        for (const peak of peaks) {
            const freqHz = binToFreq(peak.binIndex, frame.centerFreq, frame.sampleRate, frame.binCount);
            const key    = Math.round(freqHz / 1000) * 1000;

            const bwBins = estimateBandwidthBins(frame.bins, peak.binIndex);
            const bwHz   = (bwBins / frame.binCount) * frame.sampleRate;

            const leftPct  = ((freqHz - bwHz / 2 - frame.centerFreq) / frame.sampleRate + 0.5) * 100;
            const rightPct = ((freqHz + bwHz / 2 - frame.centerFreq) / frame.sampleRate + 0.5) * 100;

            const existing = signals.get(key);
            if (existing) {
                existing.magnitude   = peak.magnitude;
                existing.bandwidthHz = bwHz;
                existing.lastSeen    = now;
                existing.frameCount++;
                existing.trail.push({ row, leftPct, rightPct });
                if (existing.trail.length > TRAIL_MAX_ROWS) existing.trail.shift();
            } else {
                signals.set(key, {
                    id: `sig_${key}`,
                    freqHz,
                    magnitude: peak.magnitude,
                    bandwidthHz: bwHz,
                    modulation: null,
                    confidence: null,
                    top3: [],
                    firstSeen: now,
                    lastSeen: now,
                    frameCount: 1,
                    trail: [],
                });
            }
        }

        for (const [key, sig] of signals) {
            if (now - sig.lastSeen > SIGNAL_TIMEOUT_MS) signals.delete(key);
        }

        return signals;
    });
}

/**
 * Called by sdr.js when a classification WebSocket message arrives.
 */
export function applyClassification(msg) {
    const { modulation, confidence, top3, center_freq_hz } = msg;

    activeSignals.update(signals => {
        let closest = null, minDist = Infinity;
        for (const [, sig] of signals) {
            const dist = Math.abs(sig.freqHz - center_freq_hz);
            if (dist < minDist) { minDist = dist; closest = sig; }
        }
        if (closest && minDist < 50000) {
            closest.modulation = modulation;
            closest.confidence = confidence;
            closest.top3       = top3 ?? [];
        }
        return signals;
    });
}
