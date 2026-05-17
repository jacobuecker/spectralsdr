<script>
    import { fftFrame, showBandPlan } from '../stores/sdr.js';
    import { getBandsInRange } from '../utils/bandPlan.js';

    // Must match SpectrumOverlay.svelte padding constants exactly.
    const PAD_LEFT   = 52;
    const PAD_RIGHT  = 8;
    const PAD_TOP    = 8;
    const PAD_BOTTOM = 24;

    export let height = 180;

    let containerWidth = 0;

    $: ph = height - PAD_TOP - PAD_BOTTOM;
    $: pw = Math.max(0, containerWidth - PAD_LEFT - PAD_RIGHT);

    $: frame = $fftFrame;

    $: visibleBands = frame && pw > 0
        ? getBandsInRange(
            frame.centerFreq - frame.sampleRate / 2,
            frame.centerFreq + frame.sampleRate / 2
          )
        : [];

    function freqToX(freq) {
        const lo = frame.centerFreq - frame.sampleRate / 2;
        const hi = frame.centerFreq + frame.sampleRate / 2;
        return PAD_LEFT + ((freq - lo) / (hi - lo)) * pw;
    }

    function bandGeom(band) {
        const x1 = Math.max(PAD_LEFT, freqToX(band.lo));
        const x2 = Math.min(PAD_LEFT + pw, freqToX(band.hi));
        return { x: x1, w: Math.max(0, x2 - x1) };
    }
</script>

{#if $showBandPlan && frame && containerWidth > 0}
<div
    class="band-plan"
    bind:clientWidth={containerWidth}
    style="height:{height}px"
    aria-hidden="true"
>
    <svg
        width={containerWidth}
        height={height}
        class="band-svg"
    >
        {#each visibleBands as band}
            {@const g = bandGeom(band)}
            {#if g.w > 0}
                <!-- Band fill -->
                <rect
                    x={g.x}
                    y={PAD_TOP}
                    width={g.w}
                    height={ph}
                    fill={band.color}
                    opacity="0.12"
                />
                <!-- Top edge line -->
                <line
                    x1={g.x} y1={PAD_TOP}
                    x2={g.x + g.w} y2={PAD_TOP}
                    stroke={band.color}
                    stroke-opacity="0.35"
                    stroke-width="1"
                />
                <!-- Band label (only when wide enough) -->
                {#if g.w > 28}
                    <text
                        x={g.x + g.w / 2}
                        y={PAD_TOP + ph - 5}
                        fill={band.color}
                        opacity="0.8"
                        font-family="JetBrains Mono, monospace"
                        font-size="9"
                        text-anchor="middle"
                        dominant-baseline="auto"
                    >{band.name}</text>
                {/if}
            {/if}
        {/each}
    </svg>
</div>
{:else}
<!-- Keep element for bind:clientWidth even when hidden -->
<div
    class="band-plan"
    bind:clientWidth={containerWidth}
    style="height:{height}px; visibility:hidden; pointer-events:none"
    aria-hidden="true"
></div>
{/if}

<style>
    .band-plan {
        position: absolute;
        inset: 0;
        pointer-events: none;
        overflow: hidden;
    }

    .band-svg {
        display: block;
        overflow: visible;
    }
</style>
