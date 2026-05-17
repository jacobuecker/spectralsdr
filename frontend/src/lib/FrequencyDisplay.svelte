<script>
    import { sdrStatus, tuningStep, tune } from '../stores/sdr.js';

    // Digit place values in Hz — index maps to char position in "####.###".
    // Index 4 is the '.' separator (null = skip).
    const DIGIT_HZ = [1e9, 1e8, 1e7, 1e6, null, 1e5, 1e4, 1e3];

    const STEP_OPTIONS = [
        { label: '1 kHz',   hz: 1_000     },
        { label: '10 kHz',  hz: 10_000    },
        { label: '100 kHz', hz: 100_000   },
        { label: '1 MHz',   hz: 1_000_000  },
        { label: '10 MHz',  hz: 10_000_000 },
    ];

    let freqHz    = 100e6;
    let pendingHz = null;

    $: if ($sdrStatus) {
        freqHz    = $sdrStatus.center_freq;
        pendingHz = null;
    }

    $: displayHz = pendingHz ?? freqHz;

    // Format as "####.###" (8 chars) — e.g. 100 MHz → ['0','1','0','0','.','0','0','0']
    $: chars = (() => {
        const mhz    = displayHz / 1e6;
        const padded = mhz.toFixed(3).padStart(8, '0');  // "0100.000"
        return padded.split('');                           // 8 chars with embedded '.'
    })();

    function adjustFreq(charIdx, dir) {
        const dHz = DIGIT_HZ[charIdx];
        if (!dHz) return;
        const next = Math.max(1_000, (pendingHz ?? freqHz) + dir * dHz);
        pendingHz = next;
        tune(next);
    }

    function onDigitMouseDown(e, charIdx) {
        e.preventDefault();
        adjustFreq(charIdx, e.button === 2 ? -1 : +1);
    }

    function onDigitContext(e, charIdx) {
        e.preventDefault();
        adjustFreq(charIdx, -1);
    }

    function onDigitWheel(e, charIdx) {
        e.preventDefault();
        adjustFreq(charIdx, e.deltaY < 0 ? +1 : -1);
    }
</script>

<div class="freq-display">
    <div class="lcd-row">
        {#each chars as ch, i}
            {#if ch === '.'}
                <span class="dec-pt">.</span>
            {:else}
                <!-- svelte-ignore a11y-click-events-have-key-events -->
                <!-- svelte-ignore a11y-no-static-element-interactions -->
                <span
                    class="digit-wrap"
                    on:mousedown={e => onDigitMouseDown(e, i)}
                    on:contextmenu={e => onDigitContext(e, i)}
                    on:wheel|preventDefault={e => onDigitWheel(e, i)}
                    title="Scroll or click to tune this digit"
                >
                    <span class="ghost">8</span>
                    <span class="active">{ch}</span>
                </span>
            {/if}
        {/each}
        <span class="unit">MHz</span>
    </div>

    <div class="step-row">
        {#each STEP_OPTIONS as opt}
            <button
                class="step-btn"
                class:active={$tuningStep === opt.hz}
                on:click={() => tuningStep.set(opt.hz)}
                title="Set tuning step to {opt.label}  ([/] to cycle)"
            >{opt.label}</button>
        {/each}
    </div>
</div>

<style>
    .freq-display {
        display: flex;
        flex-direction: column;
        justify-content: center;
        gap: 3px;
        padding: 0 10px;
        flex-shrink: 0;
        user-select: none;
    }

    .lcd-row {
        display: flex;
        align-items: baseline;
        gap: 0;
        line-height: 1;
    }

    /* Each digit slot: ghost (dim '8') + active digit layered */
    .digit-wrap {
        position: relative;
        display: inline-block;
        cursor: ns-resize;
    }

    /* Hidden '8' sizes the wrapper; ghost and active overlay it */
    .digit-wrap::before {
        content: '8';
        font-family: 'DSEG7Classic', 'Courier New', monospace;
        font-size: 24px;
        visibility: hidden;
        display: block;
        line-height: 1;
    }

    .ghost,
    .active {
        font-family: 'DSEG7Classic', 'Courier New', monospace;
        font-size: 24px;
        line-height: 1;
        position: absolute;
        inset: 0;
        display: flex;
        align-items: center;
        justify-content: center;
    }

    .ghost  { color: #0b2820; }
    .active { color: #00e5cc; text-shadow: 0 0 8px rgba(0, 229, 204, 0.5); }

    .dec-pt {
        font-family: 'DSEG7Classic', 'Courier New', monospace;
        font-size: 24px;
        color: #00e5cc;
        text-shadow: 0 0 6px rgba(0, 229, 204, 0.45);
        line-height: 1;
        align-self: flex-end;
        padding-bottom: 1px;
        margin: 0 1px;
    }

    .unit {
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        letter-spacing: 0.06em;
        color: #8a9bb0;
        align-self: flex-end;
        padding-bottom: 3px;
        margin-left: 5px;
    }

    /* Step buttons */
    .step-row {
        display: flex;
        gap: 2px;
    }

    .step-btn {
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        letter-spacing: 0.03em;
        color: #8a9bb0;
        background: transparent;
        border: 1px solid #1e2530;
        padding: 1px 4px;
        cursor: pointer;
        white-space: nowrap;
        transition: color 0.1s, border-color 0.1s;
    }

    .step-btn:hover { color: #e8edf5; border-color: #8a9bb0; }

    .step-btn.active {
        color: #00e5cc;
        border-color: #00e5cc;
    }
</style>
