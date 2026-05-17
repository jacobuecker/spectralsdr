import { writable } from 'svelte/store';

export const anomalyEvents   = writable([]);
export const baselineReady   = writable(false);
export const baselineProgress = writable(0);  // 0–100
export const latestAnomaly   = writable(null); // most recent anomaly event for highlight

export function addAnomalyEvent(msg) {
    const match = msg.description?.match(/(\d+)%/);
    if (match) {
        baselineProgress.set(parseInt(match[1]));
        baselineReady.set(false);
    } else {
        baselineReady.set(true);
        baselineProgress.set(100);
    }

    if (msg.is_anomaly) {
        latestAnomaly.set({ ...msg, receivedAt: Date.now() });
    }

    if (!msg.is_anomaly) return;

    anomalyEvents.update(events => {
        const newEvent = {
            id: Date.now(),
            ...msg,
            receivedAt: new Date().toLocaleTimeString()
        };
        return [newEvent, ...events].slice(0, 50);
    });
}

export function clearAnomalyEvents() {
    anomalyEvents.set([]);
    latestAnomaly.set(null);
}
