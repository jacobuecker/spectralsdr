<script>
    import { selectedSignal } from '../stores/signals.js';
    import { formatFreq } from '../utils/frameParser.js';
    import { modulationColor } from '../utils/modulation.js';
    import { sendCommand } from '../stores/sdr.js';

    $: entry  = $selectedSignal;
    $: sig    = entry?.signal ?? null;
    $: color  = sig ? modulationColor(sig.modulation) : '#888';
    $: screenX = entry?.screenX ?? 0;
    $: screenY = entry?.screenY ?? 0;

    // Clamp to viewport
    const POP_W = 280;
    const POP_H = 260;
    $: left = Math.min(Math.max(8, screenX - POP_W / 2), window.innerWidth - POP_W - 8);
    $: top  = Math.max(8, screenY - POP_H - 12);

    function close() { selectedSignal.set(null); }

    function fmtBw(hz) {
        if (!hz) return '—';
        if (hz >= 1e6) return '~' + (hz / 1e6).toFixed(2) + ' MHz';
        if (hz >= 1e3) return '~' + (hz / 1e3).toFixed(0) + ' kHz';
        return '~' + hz.toFixed(0) + ' Hz';
    }

    function fmtTime(ms) {
        if (!ms) return '—';
        const d = new Date(ms);
        return d.toLocaleTimeString('en-GB', { hour12: false });
    }

    function barWidth(conf) {
        return Math.round((conf ?? 0) * 100);
    }

    function askAI(signal) {
        sendCommand({
            cmd:           'get_hint',
            modulation:    signal.modulation ?? 'unknown',
            confidence:    signal.confidence ?? 0,
            center_freq_hz: signal.freqHz,
            bandwidth_hz:  signal.bandwidthHz ?? null,
            top3:          signal.top3 ?? null,
        });
        selectedSignal.set(null); // close popover
    }
</script>

{#if sig}
<!-- svelte-ignore a11y-click-events-have-key-events -->
<!-- svelte-ignore a11y-no-static-element-interactions -->
<div
    class="popover"
    style="left:{left}px; top:{top}px;"
    on:click|stopPropagation
>
    <!-- Header -->
    <div class="pop-header">
        <span class="mod-dot" style="background:{color}; box-shadow: 0 0 6px {color}"></span>
        <span class="mod-name" style="color:{color}">{sig.modulation ?? 'Unclassified'}</span>
        <button class="close-btn" on:click={close} title="Close">✕</button>
    </div>

    <!-- Details grid -->
    <div class="detail-grid">
        <span class="lbl">Frequency</span>
        <span class="val">{formatFreq(sig.freqHz)}</span>

        <span class="lbl">Confidence</span>
        <span class="val conf-val">
            <span class="bar-track">
                <span class="bar-fill" style="width:{barWidth(sig.confidence)}%; background:{color}"></span>
            </span>
            <span class="conf-pct">{sig.confidence != null ? Math.round(sig.confidence * 100) + '%' : '—'}</span>
        </span>

        <span class="lbl">Bandwidth</span>
        <span class="val">{fmtBw(sig.bandwidthHz)}</span>

        <span class="lbl">First seen</span>
        <span class="val">{fmtTime(sig.firstSeen)}</span>

        <span class="lbl">Frames</span>
        <span class="val">{sig.frameCount}</span>
    </div>

    <!-- Top classifications -->
    {#if sig.top3 && sig.top3.length > 0}
    <div class="top-section">
        <div class="top-header">TOP CLASSIFICATIONS</div>
        <div class="top-divider"></div>
        {#each sig.top3 as item, i}
            {@const tc = modulationColor(item.modulation ?? item.label)}
            <div class="top-row">
                <span class="top-rank">{i + 1}.</span>
                <span class="top-mod" style="color:{tc}">{item.modulation ?? item.label}</span>
                <span class="bar-track top-bar">
                    <span class="bar-fill" style="width:{barWidth(item.confidence ?? item.prob)}%; background:{tc}"></span>
                </span>
                <span class="top-pct">{Math.round((item.confidence ?? item.prob ?? 0) * 100)}%</span>
            </div>
        {/each}
    </div>
    {/if}

    <!-- Ask AI button -->
    <div class="ai-row">
        <button
            class="ai-btn"
            on:click={() => askAI(sig)}
        >🤖 Ask AI</button>
    </div>
</div>
{/if}

<style>
    .popover {
        position: fixed;
        width: 280px;
        background: #111318;
        border: 1px solid #1e2530;
        padding: 14px 16px;
        z-index: 300;
        animation: pop-in 150ms ease-out;
        box-shadow: 0 8px 32px rgba(0,0,0,0.6);
    }

    @keyframes pop-in {
        from { transform: scale(0.9); opacity: 0; }
        to   { transform: scale(1);   opacity: 1; }
    }

    .pop-header {
        display: flex;
        align-items: center;
        gap: 8px;
        margin-bottom: 12px;
    }

    .mod-dot {
        width: 8px;
        height: 8px;
        border-radius: 50%;
        flex-shrink: 0;
    }

    .mod-name {
        font-family: 'JetBrains Mono', monospace;
        font-size: 13px;
        font-weight: bold;
        flex: 1;
    }

    .close-btn {
        background: transparent;
        border: 1px solid #1e2530;
        color: #8a9bb0;
        width: 20px;
        height: 20px;
        font-size: 10px;
        cursor: pointer;
        display: flex;
        align-items: center;
        justify-content: center;
        padding: 0;
        transition: color 0.1s, border-color 0.1s;
    }

    .close-btn:hover { color: #ff4040; border-color: #ff4040; }

    .detail-grid {
        display: grid;
        grid-template-columns: 80px 1fr;
        gap: 5px 8px;
        margin-bottom: 12px;
    }

    .lbl {
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        letter-spacing: 0.06em;
        color: #8a9bb0;
        align-self: center;
        white-space: nowrap;
    }

    .val {
        font-family: 'JetBrains Mono', monospace;
        font-size: 11px;
        color: #e8edf5;
        align-self: center;
        white-space: nowrap;
    }

    .conf-val {
        display: flex;
        align-items: center;
        gap: 6px;
    }

    .bar-track {
        flex: 1;
        height: 4px;
        background: #1e2530;
        border-radius: 2px;
        overflow: hidden;
        display: inline-block;
        vertical-align: middle;
        min-width: 60px;
    }

    .bar-fill {
        display: block;
        height: 100%;
        border-radius: 2px;
        transition: width 0.3s;
    }

    .conf-pct {
        font-size: 10px;
        color: #8a9bb0;
        min-width: 28px;
        text-align: right;
    }

    /* Top classifications */
    .top-section { margin-bottom: 10px; }

    .top-header {
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        letter-spacing: 0.1em;
        color: #8a9bb0;
        margin-bottom: 4px;
    }

    .top-divider {
        height: 1px;
        background: #1e2530;
        margin-bottom: 6px;
    }

    .top-row {
        display: flex;
        align-items: center;
        gap: 6px;
        margin-bottom: 4px;
    }

    .top-rank {
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        color: #8a9bb0;
        min-width: 14px;
    }

    .top-mod {
        font-family: 'JetBrains Mono', monospace;
        font-size: 10px;
        font-weight: bold;
        min-width: 52px;
    }

    .top-bar {
        flex: 1;
        min-width: unset;
    }

    .top-pct {
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        color: #8a9bb0;
        min-width: 28px;
        text-align: right;
    }

    /* Ask AI */
    .ai-row {
        display: flex;
        justify-content: center;
        padding-top: 4px;
        border-top: 1px solid #1e2530;
        margin-top: 4px;
    }

    .ai-btn {
        font-family: 'JetBrains Mono', monospace;
        font-size: 10px;
        letter-spacing: 0.06em;
        padding: 5px 20px;
        background: transparent;
        border: 1px solid #1e2530;
        color: #00e5cc;
        cursor: pointer;
        width: 100%;
        transition: background 0.15s, border-color 0.15s;
    }

    .ai-btn:hover {
        background: rgba(0, 229, 204, 0.08);
        border-color: #00e5cc;
    }
</style>
