<script>
    import { connectionState, sdrStatus, dbfsMin, dbfsMax,
             setGain, setSampleRate, setAgc,
             agcEnabled, waterfallSpeed, showBandPlan,
             tuningStep, addBookmark, fftFrame } from '../stores/sdr.js';
    import { formatFreq } from '../utils/frameParser.js';
    import FrequencyDisplay from './FrequencyDisplay.svelte';
    import { peakThreshold, peakMinSpacing, activeSignals } from '../stores/signals.js';
    import { get } from 'svelte/store';

    // ── Gain ─────────────────────────────────────────────────────────
    let gain = 32.0;

    $: if ($sdrStatus && $sdrStatus.gain !== undefined) {
        gain = $sdrStatus.gain;
    }

    function onGainChange() {
        if (!$agcEnabled) setGain(parseFloat(gain));
    }

    function onAgcToggle() {
        agcEnabled.update(v => !v);
        setAgc($agcEnabled);
    }

    // ── Sample rate ───────────────────────────────────────────────────
    const RATES = [
        { label: '1.024 MS/s', hz: 1024000  },
        { label: '1.536 MS/s', hz: 1536000  },
        { label: '2.048 MS/s', hz: 2048000  },
        { label: '2.4 MS/s',   hz: 2400000  },
        { label: '3.2 MS/s',   hz: 3200000  },
    ];
    let selectedRate = 2400000;

    function onRateChange() { setSampleRate(selectedRate); }

    // ── dBFS range ────────────────────────────────────────────────────
    let floor   = -120;
    let ceiling = -20;

    $: dbfsMin.set(floor);
    $: dbfsMax.set(ceiling);

    // ── Waterfall speed ───────────────────────────────────────────────
    const SPEED_LABELS = { 1: '1×', 2: '½×', 3: '⅓×', 4: '¼×' };

    // ── Bookmark save form ────────────────────────────────────────────
    let saveFormOpen = false;
    let bookmarkLabel = '';

    function openSaveForm() {
        bookmarkLabel = '';
        saveFormOpen  = true;
        // Focus the input on next tick
        setTimeout(() => document.getElementById('bm-label-input')?.focus(), 0);
    }

    function confirmSave() {
        const freq = $sdrStatus?.center_freq;
        if (!freq) { saveFormOpen = false; return; }
        addBookmark(bookmarkLabel, freq);
        saveFormOpen = false;
    }

    function cancelSave() { saveFormOpen = false; }

    function onSaveKeydown(e) {
        if (e.key === 'Enter')  confirmSave();
        if (e.key === 'Escape') cancelSave();
    }

    // ── Detection settings ────────────────────────────────────────────
    let detectionOpen = false;
    let floorVal = -80;        // mirrors peakThreshold
    let minSpacingKHz = 20;    // display value in kHz

    $: peakThreshold.set(floorVal);

    function onMinSpacingChange() {
        const frame = get(fftFrame);
        const sr = frame?.sampleRate ?? 2048000;
        const bc = frame?.binCount  ?? 2048;
        const bins = Math.max(1, Math.round(minSpacingKHz * 1000 / sr * bc));
        peakMinSpacing.set(bins);
    }

    $: signalCount = $activeSignals.size;

    // ── Connection dot ────────────────────────────────────────────────
    const DOT_COLOR = {
        disconnected: '#8a9bb0',
        connecting:   '#ffb300',
        connected:    '#00e5cc',
        error:        '#ff4040',
    };
</script>

<div class="controls">

    <!-- Frequency LCD + step selector -->
    <FrequencyDisplay />

    <div class="sep"></div>

    <!-- Gain group -->
    <div class="group">
        <div class="lbl-row">
            <label class="lbl">GAIN (dB)</label>
            <button
                class="agc-btn"
                class:agc-on={$agcEnabled}
                on:click={onAgcToggle}
                title="{$agcEnabled ? 'Disable' : 'Enable'} automatic gain control"
            >AGC</button>
        </div>
        <div class="gain-row">
            <input
                type="range"
                min="0" max="50" step="0.5"
                bind:value={gain}
                on:change={onGainChange}
                class="gain-slider"
                disabled={$agcEnabled}
            />
            <span class="gain-val" class:muted={$agcEnabled}>{parseFloat(gain).toFixed(1)}</span>
        </div>
    </div>

    <div class="sep"></div>

    <!-- dBFS range group -->
    <div class="group">
        <label class="lbl">FLOOR / CEILING (dBFS)</label>
        <div class="dbfs-row">
            <input
                type="number" class="dbfs-input"
                bind:value={floor}
                min="-140" max="-10" step="5"
                title="Noise floor dBFS"
            />
            <span class="dbfs-sep">→</span>
            <input
                type="number" class="dbfs-input"
                bind:value={ceiling}
                min="-100" max="0" step="5"
                title="Signal ceiling dBFS"
            />
        </div>
    </div>

    <div class="sep"></div>

    <!-- Sample rate group -->
    <div class="group">
        <label class="lbl">SAMPLE RATE</label>
        <select class="rate-select" bind:value={selectedRate} on:change={onRateChange}>
            {#each RATES as r}
                <option value={r.hz}>{r.label}</option>
            {/each}
        </select>
    </div>

    <div class="sep"></div>

    <!-- Waterfall speed group -->
    <div class="group">
        <label class="lbl">WF SPEED</label>
        <div class="speed-row">
            <input
                type="range"
                min="1" max="4" step="1"
                bind:value={$waterfallSpeed}
                class="speed-slider"
                title="Waterfall scroll speed"
            />
            <span class="speed-val">{SPEED_LABELS[$waterfallSpeed] ?? '—'}</span>
        </div>
    </div>

    <div class="sep"></div>

    <!-- Detection settings (collapsible) -->
    <div class="group detect-group">
        <button
            class="detect-header"
            class:detect-open={detectionOpen}
            on:click={() => detectionOpen = !detectionOpen}
            title="Toggle detection settings"
        >
            DETECTION
            <span class="sig-count">{signalCount} SIG{signalCount === 1 ? '' : 'S'}</span>
            <span class="caret">{detectionOpen ? '▲' : '▼'}</span>
        </button>

        {#if detectionOpen}
        <div class="detect-body">
            <div class="detect-row">
                <label class="lbl">FLOOR</label>
                <input
                    type="range"
                    min="-120" max="-40" step="1"
                    bind:value={floorVal}
                    class="detect-slider"
                    title="Peak detection threshold (dBFS)"
                />
                <span class="detect-val">{floorVal} dB</span>
            </div>
            <div class="detect-row">
                <label class="lbl">MIN SEP</label>
                <input
                    type="number"
                    min="1" max="500" step="1"
                    bind:value={minSpacingKHz}
                    on:change={onMinSpacingChange}
                    class="detect-num"
                    title="Minimum spacing between detected peaks (kHz)"
                />
                <span class="detect-val">kHz</span>
            </div>
        </div>
        {/if}
    </div>

    <!-- Spacer -->
    <div class="spacer"></div>

    <!-- BANDS toggle + Save bookmark -->
    <div class="action-group">
        <button
            class="action-btn"
            class:active={$showBandPlan}
            on:click={() => showBandPlan.update(v => !v)}
            title="Toggle band plan overlay (B)"
        >BANDS</button>

        {#if saveFormOpen}
            <div class="save-form">
                <input
                    id="bm-label-input"
                    class="bm-input"
                    type="text"
                    placeholder="Label (optional)"
                    bind:value={bookmarkLabel}
                    on:keydown={onSaveKeydown}
                />
                <button class="save-confirm" on:click={confirmSave} title="Save bookmark">✓</button>
                <button class="save-cancel"  on:click={cancelSave}  title="Cancel">✕</button>
            </div>
        {:else}
            <button
                class="action-btn star"
                on:click={openSaveForm}
                disabled={!$sdrStatus}
                title="Save current frequency as bookmark (S)"
            >☆ SAVE</button>
        {/if}
    </div>

    <div class="sep"></div>

    <!-- Connection status -->
    <div class="conn-status">
        <span
            class="dot"
            style="background:{DOT_COLOR[$connectionState] ?? '#8a9bb0'}"
        ></span>
        <span class="conn-label">
            {#if $connectionState === 'connected' && $sdrStatus}
                {formatFreq($sdrStatus.center_freq)}
            {:else}
                {$connectionState.toUpperCase()}
            {/if}
        </span>
    </div>

</div>

<style>
    .controls {
        display: flex;
        align-items: center;
        gap: 0;
        height: 56px;
        padding: 0 8px;
        background: #111318;
        border-bottom: 1px solid #1e2530;
        overflow: hidden;
        flex-shrink: 0;
    }

    .group {
        display: flex;
        flex-direction: column;
        justify-content: center;
        padding: 0 10px;
        min-width: 0;
    }

    .lbl {
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        letter-spacing: 0.08em;
        color: #8a9bb0;
        margin-bottom: 2px;
        white-space: nowrap;
    }

    .lbl-row {
        display: flex;
        align-items: center;
        gap: 6px;
        margin-bottom: 2px;
    }

    /* AGC toggle */
    .agc-btn {
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        letter-spacing: 0.08em;
        padding: 1px 5px;
        color: #8a9bb0;
        background: transparent;
        border: 1px solid #1e2530;
        cursor: pointer;
        transition: color 0.1s, border-color 0.1s, background 0.1s;
    }

    .agc-btn:hover { color: #e8edf5; border-color: #8a9bb0; }

    .agc-btn.agc-on {
        color: #00e5cc;
        border-color: #00e5cc;
        background: rgba(0, 229, 204, 0.08);
    }

    .gain-row, .dbfs-row, .speed-row {
        display: flex;
        align-items: center;
        gap: 4px;
    }

    /* Gain slider */
    .gain-slider {
        width: 80px;
        height: 4px;
        accent-color: #00e5cc;
        cursor: pointer;
    }

    .gain-slider:disabled { opacity: 0.35; cursor: not-allowed; }

    .gain-val {
        font-family: 'JetBrains Mono', monospace;
        font-size: 11px;
        color: #00e5cc;
        min-width: 28px;
        transition: opacity 0.2s;
    }

    .gain-val.muted { opacity: 0.3; }

    /* dBFS inputs */
    .dbfs-input {
        width: 48px;
        text-align: right;
        padding: 2px 4px;
        font-size: 12px;
        height: 20px;
    }

    .dbfs-sep {
        font-size: 11px;
        color: #8a9bb0;
        padding: 0 1px;
    }

    /* Sample rate */
    .rate-select {
        height: 20px;
        padding: 0 4px;
        font-size: 11px;
    }

    /* Waterfall speed */
    .speed-slider {
        width: 60px;
        height: 4px;
        accent-color: #00e5cc;
        cursor: pointer;
    }

    .speed-val {
        font-family: 'JetBrains Mono', monospace;
        font-size: 11px;
        color: #8a9bb0;
        min-width: 22px;
    }

    /* Detection */
    .detect-group {
        position: relative;
        padding: 0 10px;
    }

    .detect-header {
        display: flex;
        align-items: center;
        gap: 6px;
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        letter-spacing: 0.08em;
        color: #8a9bb0;
        background: transparent;
        border: none;
        cursor: pointer;
        padding: 0;
        white-space: nowrap;
        transition: color 0.1s;
    }

    .detect-header:hover { color: #e8edf5; }
    .detect-header.detect-open { color: #00e5cc; }

    .sig-count {
        font-size: 9px;
        color: #00e5cc;
        min-width: 40px;
    }

    .caret {
        font-size: 7px;
        color: #8a9bb0;
    }

    .detect-body {
        position: absolute;
        top: 100%;
        left: 0;
        background: #111318;
        border: 1px solid #1e2530;
        padding: 8px 12px;
        min-width: 200px;
        z-index: 100;
        display: flex;
        flex-direction: column;
        gap: 6px;
    }

    .detect-row {
        display: flex;
        align-items: center;
        gap: 6px;
    }

    .detect-slider {
        width: 80px;
        height: 4px;
        accent-color: #00e5cc;
        cursor: pointer;
    }

    .detect-num {
        width: 52px;
        text-align: right;
        padding: 2px 4px;
        font-size: 11px;
        height: 20px;
        background: #0a0c0f;
        border: 1px solid #1e2530;
        color: #e8edf5;
    }

    .detect-val {
        font-family: 'JetBrains Mono', monospace;
        font-size: 10px;
        color: #8a9bb0;
        white-space: nowrap;
        min-width: 36px;
    }

    /* Separator */
    .sep {
        width: 1px;
        height: 36px;
        background: #1e2530;
        flex-shrink: 0;
    }

    .spacer { flex: 1; }

    /* Action buttons group */
    .action-group {
        display: flex;
        align-items: center;
        gap: 4px;
        padding: 0 8px;
        flex-shrink: 0;
    }

    .action-btn {
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        letter-spacing: 0.08em;
        padding: 3px 8px;
        color: #8a9bb0;
        background: transparent;
        border: 1px solid #1e2530;
        cursor: pointer;
        white-space: nowrap;
        transition: color 0.1s, border-color 0.1s, background 0.1s;
    }

    .action-btn:hover:not(:disabled) {
        color: #e8edf5;
        border-color: #8a9bb0;
    }

    .action-btn:disabled { opacity: 0.3; cursor: not-allowed; }

    .action-btn.active {
        color: #00e5cc;
        border-color: #00e5cc;
        background: rgba(0, 229, 204, 0.06);
    }

    .action-btn.star { color: #ffb300; }
    .action-btn.star:hover:not(:disabled) { border-color: #ffb300; }

    /* Inline bookmark save form */
    .save-form {
        display: flex;
        align-items: center;
        gap: 3px;
    }

    .bm-input {
        width: 110px;
        height: 20px;
        padding: 0 6px;
        font-size: 11px;
        background: #0a0c0f;
        border: 1px solid #00e5cc;
        color: #e8edf5;
        outline: none;
    }

    .save-confirm, .save-cancel {
        width: 20px;
        height: 20px;
        padding: 0;
        font-size: 11px;
        display: flex;
        align-items: center;
        justify-content: center;
        cursor: pointer;
        background: transparent;
        border: 1px solid #1e2530;
        color: #8a9bb0;
        transition: color 0.1s, border-color 0.1s;
    }

    .save-confirm:hover { color: #00e5cc; border-color: #00e5cc; }
    .save-cancel:hover  { color: #ff4040; border-color: #ff4040; }

    /* Connection status */
    .conn-status {
        display: flex;
        align-items: center;
        gap: 6px;
        padding: 0 10px;
        flex-shrink: 0;
    }

    .dot {
        width: 8px;
        height: 8px;
        border-radius: 50%;
        flex-shrink: 0;
        box-shadow: 0 0 6px currentColor;
    }

    .conn-label {
        font-family: 'JetBrains Mono', monospace;
        font-size: 11px;
        color: #8a9bb0;
        white-space: nowrap;
    }
</style>
