import { writable } from 'svelte/store';

// 'idle' | 'thinking' | 'ready' | 'error'
export const hintState  = writable('idle');
export const hintText   = writable('');
export const hintSource = writable('');   // 'ollama' | 'claude' | 'error'
export const hintFreqHz = writable(null);

export function handleHintMessage(msg) {
    if (msg.type === 'hint_thinking') {
        hintState.set('thinking');
        hintText.set('');
        hintFreqHz.set(msg.center_freq_hz ?? null);
    } else if (msg.type === 'hint') {
        const text = msg.hint ?? '';
        hintState.set(msg.source === 'error' ? 'error' : 'ready');
        hintText.set(text);
        hintSource.set(msg.source ?? '');
        hintFreqHz.set(msg.center_freq_hz ?? null);
    }
}

export function clearHint() {
    hintState.set('idle');
    hintText.set('');
}
