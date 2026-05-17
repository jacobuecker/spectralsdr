import { writable } from 'svelte/store';
import { get as sidecarGet, del as sidecarDel } from '../lib/sidecar.js';

export const signalLogEntries = writable([]);
export const signalLogTotal   = writable(0);
export const signalLogLoading = writable(false);

const PAGE_SIZE = 50;

export async function fetchSignalLog(page = 0) {
    signalLogLoading.set(true);
    try {
        const offset = page * PAGE_SIZE;
        const data = await sidecarGet(`/storage/signal-log?limit=${PAGE_SIZE}&offset=${offset}`);
        signalLogEntries.set(Array.isArray(data) ? data : []);
        // Fetch total count (unsliced)
        const all = await sidecarGet('/storage/signal-log?limit=100000&offset=0');
        signalLogTotal.set(Array.isArray(all) ? all.length : 0);
    } catch {
        signalLogEntries.set([]);
    } finally {
        signalLogLoading.set(false);
    }
}

export async function clearSignalLog() {
    await sidecarDel('/storage/signal-log');
    signalLogEntries.set([]);
    signalLogTotal.set(0);
}
