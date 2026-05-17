import { writable, get } from 'svelte/store';
import { parseFrame } from '../utils/frameParser.js';
import { applyClassification } from './signals.js';
import { addAnomalyEvent } from './anomaly.js';
import { handleHintMessage } from './hints.js';
import * as sidecar from '../lib/sidecar.js';

// ── Connection config ──────────────────────────────────────────────
export const serverHost = writable('localhost');
export const serverPort = writable(7373);

// ── Connection state ───────────────────────────────────────────────
// 'disconnected' | 'connecting' | 'connected' | 'error'
export const connectionState = writable('disconnected');
export const connectionError = writable('');

// ── SDR hardware device state ──────────────────────────────────────
export const deviceConnected = writable(true);
export const deviceError     = writable('');

// ── Live SDR data ──────────────────────────────────────────────────
// { seq, centerFreq, sampleRate, binCount, bins: Float32Array }
export const fftFrame = writable(null);

// ── SDR status (from JSON status messages) ─────────────────────────
// { type: 'status', center_freq, sample_rate, gain, fft_size }
export const sdrStatus = writable(null);

// ── dBFS display range (user-adjustable, display-only) ────────────
export const dbfsMin = writable(-120);
export const dbfsMax = writable(-20);

// ── Tuning & display settings ──────────────────────────────────────
export const tuningStep    = writable(100_000);   // Hz
export const agcEnabled    = writable(false);
export const waterfallSpeed = writable(1);        // 1=every frame, 2=every other, …
export const showBandPlan  = writable(true);

// ── Persistent bookmarks ───────────────────────────────────────────
// Records from sidecar: { id, label, freq_hz, note, modulation, color, created_at }
export const bookmarks        = writable([]);
export const bookmarksLoading = writable(false);

export async function loadBookmarks() {
    bookmarksLoading.set(true);
    try {
        const data = await sidecar.get('/storage/bookmarks');
        bookmarks.set(Array.isArray(data) ? data : []);
    } catch {
        bookmarks.set([]);
    } finally {
        bookmarksLoading.set(false);
    }
}

export async function addBookmark(label, freqHz, extra = {}) {
    const status = get(sdrStatus);
    const record = await sidecar.post('/storage/bookmarks', {
        label: label.trim() || formatBookmarkLabel(freqHz),
        freq_hz: freqHz,
        gain_db: status?.gain ?? null,
        ...extra,
    });
    bookmarks.update(bs => [...bs, record]);
}

export async function removeBookmark(id) {
    await sidecar.del(`/storage/bookmarks/${id}`);
    bookmarks.update(bs => bs.filter(b => b.id !== id));
}

export async function updateBookmark(id, updates) {
    const updated = await sidecar.put(`/storage/bookmarks/${id}`, updates);
    bookmarks.update(bs => bs.map(b => b.id === id ? updated : b));
}

export function recallBookmark(id) {
    const b = get(bookmarks).find(b => b.id === id);
    if (b) tune(b.freq_hz);
}

function formatBookmarkLabel(hz) {
    const mhz = hz / 1e6;
    return mhz >= 1000
        ? (mhz / 1000).toFixed(3) + ' GHz'
        : mhz.toFixed(3) + ' MHz';
}

// ── Internal WebSocket instance ────────────────────────────────────
let ws = null;

/**
 * Connect to the spectrald WebSocket server.
 * Handles binary FFT frames and JSON status messages.
 */
export function connect() {
    const host = get(serverHost);
    const port = get(serverPort);
    const url  = `ws://${host}:${port}`;

    if (ws) { ws.onclose = null; ws.close(); ws = null; }

    connectionState.set('connecting');
    connectionError.set('');

    ws = new WebSocket(url);
    ws.binaryType = 'arraybuffer';

    ws.onopen = () => {
        connectionState.set('connected');
        sendCommand({ cmd: 'get_status' });
    };

    ws.onmessage = (event) => {
        if (event.data instanceof ArrayBuffer) {
            const frame = parseFrame(event.data);
            if (frame) fftFrame.set(frame);
        } else {
            try {
                const msg = JSON.parse(event.data);
                if (msg.type === 'status')         sdrStatus.set(msg);
                if (msg.type === 'classification') applyClassification(msg);
                if (msg.type === 'anomaly')        addAnomalyEvent(msg);
                if (msg.type === 'hint' || msg.type === 'hint_thinking') handleHintMessage(msg);
                if (msg.type === 'device_error') {
                    deviceConnected.set(false);
                    deviceError.set(msg.message);
                }
                if (msg.type === 'device_connected') {
                    deviceConnected.set(true);
                    deviceError.set('');
                }
            } catch {
                console.warn('SpectralSDR: unparseable text frame', event.data);
            }
        }
    };

    ws.onerror = () => {
        connectionState.set('error');
        connectionError.set(`Could not connect to ${url}`);
    };

    ws.onclose = () => {
        if (get(connectionState) !== 'error') {
            connectionState.set('disconnected');
        }
        ws = null;
    };
}

export function disconnect() {
    if (ws) { ws.onclose = null; ws.close(); ws = null; }
    connectionState.set('disconnected');
    fftFrame.set(null);
    sdrStatus.set(null);
}

/** Send a JSON control command to spectrald. No-op if not connected. */
export function sendCommand(cmd) {
    if (ws && ws.readyState === WebSocket.OPEN) {
        ws.send(JSON.stringify(cmd));
    }
}

export function tune(freqHz)      { sendCommand({ cmd: 'tune',     freq: freqHz }); }
export function setGain(db)       { sendCommand({ cmd: 'set_gain', gain: db });     }
export function setSampleRate(hz) { sendCommand({ cmd: 'set_rate', rate: hz });     }
export function setAgc(enabled)   { sendCommand({ cmd: 'set_agc',  enabled });      }
