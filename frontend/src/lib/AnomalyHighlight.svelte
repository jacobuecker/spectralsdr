<script>
    import { onDestroy } from 'svelte';
    import { fftFrame } from '../stores/sdr.js';
    import { latestAnomaly, baselineReady } from '../stores/anomaly.js';

    export let height = 180;

    const PAD_LEFT   = 52;
    const PAD_RIGHT  = 8;
    const PAD_TOP    = 8;
    const PAD_BOTTOM = 24;

    const FADE_AFTER_MS = 8000;

    let containerWidth = 0;

    $: pw = Math.max(0, containerWidth - PAD_LEFT - PAD_RIGHT);
    $: ph = height - PAD_TOP - PAD_BOTTOM;

    // Fade-out timer
    let fadeTimer = null;
    let visible = false;

    // Current highlight rect (in SVG coords)
    let rectX = 0;
    let rectW = 0;

    // Color based on event type
    const TYPE_COLORS = {
        new_signal:  '#ef5350',
        signal_lost: '#4fc3f7',
        power_spike: '#ffb300',
        wideband:    '#ff7043',
    };

    function freqToX(freqHz, frame) {
        const lo = frame.centerFreq - frame.sampleRate / 2;
        const hi = frame.centerFreq + frame.sampleRate / 2;
        return PAD_LEFT + ((freqHz - lo) / (hi - lo)) * pw;
    }

    let highlightColor = '#ef5350';

    $: if ($latestAnomaly && $baselineReady && $fftFrame) {
        const evt   = $latestAnomaly;
        const frame = $fftFrame;

        const freqStart = evt.affected_freq_start_hz ?? (frame.centerFreq - frame.sampleRate / 4);
        const freqEnd   = evt.affected_freq_end_hz   ?? (frame.centerFreq + frame.sampleRate / 4);

        const x0 = freqToX(freqStart, frame);
        const x1 = freqToX(freqEnd,   frame);

        rectX = Math.min(x0, x1);
        rectW = Math.max(4, Math.abs(x1 - x0));
        highlightColor = TYPE_COLORS[evt.event_type] ?? '#ef5350';

        visible = true;

        // Reset fade timer on each new anomaly
        clearTimeout(fadeTimer);
        fadeTimer = setTimeout(() => { visible = false; }, FADE_AFTER_MS);
    }

    onDestroy(() => clearTimeout(fadeTimer));
</script>

<!-- svelte-ignore a11y-no-static-element-interactions -->
<div
    class="highlight-wrap"
    bind:clientWidth={containerWidth}
    style="height: {height}px; pointer-events: none;"
>
    {#if visible && containerWidth > 0}
        <svg width="100%" height="100%" style="position: absolute; inset: 0;">
            <rect
                x={rectX}
                y={PAD_TOP}
                width={rectW}
                height={ph}
                fill={highlightColor}
                fill-opacity="0.25"
                class="anomaly-rect"
            />
            <!-- Top border line for clarity -->
            <rect
                x={rectX}
                y={PAD_TOP}
                width={rectW}
                height="2"
                fill={highlightColor}
                fill-opacity="0.6"
                class="anomaly-rect"
            />
        </svg>
    {/if}
</div>

<style>
    .highlight-wrap {
        position: absolute;
        inset: 0;
        overflow: hidden;
    }

    .anomaly-rect {
        animation: anomaly-pulse 1.5s ease-in-out infinite;
    }

    @keyframes anomaly-pulse {
        0%, 100% { opacity: 1;   }
        50%       { opacity: 0.3; }
    }
</style>
