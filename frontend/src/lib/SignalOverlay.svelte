<script>
    import { fftFrame, dbfsMin, dbfsMax } from '../stores/sdr.js';
    import { activeSignals, selectedSignal } from '../stores/signals.js';
    import { formatFreq } from '../utils/frameParser.js';
    import { modulationColor } from '../utils/modulation.js';

    export let height = 180;

    const PAD_LEFT   = 52;
    const PAD_RIGHT  = 8;
    const PAD_TOP    = 8;
    const PAD_BOTTOM = 24;

    const BOX_W = 112;
    const BOX_H = 40;

    let containerWidth = 0;

    $: pw = Math.max(0, containerWidth - PAD_LEFT - PAD_RIGHT);
    $: ph = height - PAD_TOP - PAD_BOTTOM;

    $: frame = $fftFrame;

    function freqToX(freqHz) {
        if (!frame) return null;
        const lo = frame.centerFreq - frame.sampleRate / 2;
        const hi = frame.centerFreq + frame.sampleRate / 2;
        return PAD_LEFT + ((freqHz - lo) / (hi - lo)) * pw;
    }

    function magToY(dBFS) {
        const dmin = $dbfsMin;
        const dmax = $dbfsMax;
        const t = Math.max(0, Math.min(1, (dBFS - dmin) / (dmax - dmin)));
        return PAD_TOP + ph * (1 - t);
    }

    // Build a sorted, overlap-resolved list of signal markers
    $: markers = buildMarkers($activeSignals);

    function buildMarkers(signals) {
        if (!frame || pw <= 0) return [];

        const lo = frame.centerFreq - frame.sampleRate / 2;
        const hi = frame.centerFreq + frame.sampleRate / 2;

        const items = [];
        for (const sig of signals.values()) {
            if (sig.freqHz < lo || sig.freqHz > hi) continue;
            const x = freqToX(sig.freqHz);
            if (x === null) continue;
            const yPeak = magToY(sig.magnitude);
            items.push({ sig, x, yPeak });
        }

        // Sort by x so overlap resolution is left-to-right
        items.sort((a, b) => a.x - b.x);

        // Assign label box top-y, nudging up to avoid horizontal overlaps
        const placed = [];
        for (const item of items) {
            let boxTop = Math.max(PAD_TOP + 2, item.yPeak - BOX_H - 14);

            // Check against already-placed boxes that might overlap horizontally
            for (const p of placed) {
                const xOverlap = Math.abs(item.x - p.x) < BOX_W + 4;
                if (xOverlap) {
                    const wouldOverlapY = item.x < p.x + BOX_W && p.boxTop < boxTop + BOX_H;
                    if (wouldOverlapY) {
                        boxTop = p.boxTop - BOX_H - 4;
                        boxTop = Math.max(PAD_TOP + 2, boxTop);
                    }
                }
            }

            placed.push({ ...item, boxTop });
        }

        return placed;
    }

    function confidenceGlow(sig) {
        if (!sig.modulation || sig.confidence == null) return '';
        if (sig.confidence > 0.8) {
            const c = modulationColor(sig.modulation);
            return `drop-shadow(0 0 5px ${c})`;
        }
        return '';
    }

    function onClick(e, sig) {
        e.stopPropagation();
        const rect = e.currentTarget.closest('svg').getBoundingClientRect();
        const groupEl = e.currentTarget;
        const groupRect = groupEl.getBoundingClientRect();
        selectedSignal.set({
            signal: sig,
            screenX: groupRect.left + BOX_W / 2,
            screenY: groupRect.top,
        });
    }

    function confidenceDash(sig) {
        if (!sig.modulation || sig.confidence == null) return '4,3';
        if (sig.confidence < 0.5) return '4,3';
        return '';
    }

    function fmtPct(v) {
        if (v == null) return '';
        return Math.round(v * 100) + '%';
    }

    function fmtBw(hz) {
        if (hz >= 1e6) return (hz / 1e6).toFixed(2) + ' MHz';
        if (hz >= 1e3) return (hz / 1e3).toFixed(1) + ' kHz';
        return hz.toFixed(0) + ' Hz';
    }
</script>

<!-- svelte-ignore a11y-click-events-have-key-events -->
<!-- svelte-ignore a11y-no-static-element-interactions -->
<div
    class="signal-overlay"
    bind:clientWidth={containerWidth}
    style="height:{height}px"
    on:click={() => selectedSignal.set(null)}
    aria-hidden="true"
>
    {#if frame && containerWidth > 0}
    <svg width={containerWidth} height={height} class="overlay-svg">
        <defs>
            <filter id="glow-filter" x="-50%" y="-50%" width="200%" height="200%">
                <feGaussianBlur stdDeviation="2.5" result="blur"/>
                <feMerge><feMergeNode in="blur"/><feMergeNode in="SourceGraphic"/></feMerge>
            </filter>
        </defs>

        {#each markers as { sig, x, yPeak, boxTop }}
            {@const color = sig.modulation ? modulationColor(sig.modulation) : '#8a9bb0'}
            {@const dimColor = sig.modulation
                ? modulationColor(sig.modulation) + 'aa'
                : '#8a9bb044'}
            {@const isClassified = sig.modulation != null}
            {@const conf = sig.confidence ?? 0}
            {@const bright = isClassified && conf > 0.8}

            <!-- Dashed vertical line from peak to box -->
            <line
                x1={x} y1={yPeak}
                x2={x} y2={boxTop + BOX_H}
                stroke={color}
                stroke-width="1"
                stroke-dasharray={confidenceDash(sig)}
                opacity={bright ? 0.9 : 0.55}
            />

            <!-- Peak tick -->
            <line
                x1={x - 4} y1={yPeak}
                x2={x + 4} y2={yPeak}
                stroke={color}
                stroke-width="1.5"
                opacity="0.9"
            />

            <!-- Clickable label box group -->
            <g
                class="marker-group"
                on:click={(e) => onClick(e, sig)}
                style="cursor:pointer"
                filter={bright ? 'url(#glow-filter)' : ''}
            >
                <!-- Box background -->
                <rect
                    x={x - BOX_W / 2}
                    y={boxTop}
                    width={BOX_W}
                    height={BOX_H}
                    rx="2"
                    fill="rgba(10,12,15,0.88)"
                    stroke={color}
                    stroke-width={bright ? 1.5 : 1}
                    stroke-opacity={isClassified ? (bright ? 1 : 0.7) : 0.4}
                    stroke-dasharray={isClassified ? '' : '4,2'}
                />

                <!-- Modulation + confidence row -->
                <text
                    x={x - BOX_W / 2 + 7}
                    y={boxTop + 14}
                    fill={color}
                    font-family="JetBrains Mono, monospace"
                    font-size="11"
                    font-weight="bold"
                    dominant-baseline="middle"
                >{sig.modulation ?? '???'}</text>

                {#if isClassified}
                    <text
                        x={x + BOX_W / 2 - 7}
                        y={boxTop + 14}
                        fill={dimColor}
                        font-family="JetBrains Mono, monospace"
                        font-size="10"
                        text-anchor="end"
                        dominant-baseline="middle"
                    >{fmtPct(sig.confidence)}</text>
                {/if}

                <!-- Frequency row -->
                <text
                    x={x - BOX_W / 2 + 7}
                    y={boxTop + BOX_H - 8}
                    fill="#8a9bb0"
                    font-family="JetBrains Mono, monospace"
                    font-size="9"
                    dominant-baseline="middle"
                >{formatFreq(sig.freqHz)}</text>
            </g>
        {/each}
    </svg>
    {/if}
</div>

<style>
    .signal-overlay {
        position: absolute;
        inset: 0;
        pointer-events: none;
        overflow: hidden;
    }

    .overlay-svg {
        display: block;
        overflow: visible;
    }

    .marker-group {
        pointer-events: all;
    }
</style>
