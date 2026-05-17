<script>
    import { onMount, onDestroy } from 'svelte';
    import { get } from 'svelte/store';
    import { connectionState, sdrStatus, tuningStep, showBandPlan,
             addBookmark, tune, deviceConnected, deviceError } from './stores/sdr.js';
    import ConnectionSettings from './lib/ConnectionSettings.svelte';
    import Controls           from './lib/Controls.svelte';
    import SpectrumOverlay    from './lib/SpectrumOverlay.svelte';
    import BandPlan           from './lib/BandPlan.svelte';
    import SignalOverlay      from './lib/SignalOverlay.svelte';
    import SignalPopover      from './lib/SignalPopover.svelte';
    import Waterfall          from './lib/Waterfall.svelte';
    import BookmarkPanel      from './lib/BookmarkPanel.svelte';
    import AIPanel            from './lib/AIPanel.svelte';
    import AnomalyPanel      from './lib/AnomalyPanel.svelte';
    import AnomalyHighlight  from './lib/AnomalyHighlight.svelte';

    const SPECTRUM_HEIGHT = 180;

    // ── Keyboard shortcut state ───────────────────────────────────────
    let showHelp       = false;
    let bookmarkFormEl = null; // reference forwarded from Controls

    const STEP_OPTIONS = [1_000, 10_000, 100_000, 1_000_000, 10_000_000];

    function cycleStep(dir) {
        const cur = get(tuningStep);
        const idx = STEP_OPTIONS.indexOf(cur);
        const next = STEP_OPTIONS[Math.max(0, Math.min(STEP_OPTIONS.length - 1, idx + dir))];
        tuningStep.set(next);
    }

    function stepTune(multiplier = 1) {
        const status = get(sdrStatus);
        if (!status) return;
        tune(status.center_freq + multiplier * get(tuningStep));
    }

    function handleKeydown(e) {
        // Never intercept when focus is in a text field
        const tag = e.target.tagName;
        if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT') return;

        switch (e.key) {
            case 'ArrowUp':
                e.preventDefault();
                stepTune(+1);
                break;
            case 'ArrowDown':
                e.preventDefault();
                stepTune(-1);
                break;
            case 'PageUp':
                e.preventDefault();
                stepTune(+10);
                break;
            case 'PageDown':
                e.preventDefault();
                stepTune(-10);
                break;
            case ']':
                cycleStep(+1);
                break;
            case '[':
                cycleStep(-1);
                break;
            case 'b':
            case 'B':
                showBandPlan.update(v => !v);
                break;
            case 's':
            case 'S': {
                // Open the bookmark save form in Controls (simulated click)
                const btn = document.querySelector('.action-btn.star');
                btn?.click();
                break;
            }
            case 'Escape': {
                showHelp = false;
                // Focus the bookmark label input or the first frequency digit
                const freqDigit = document.querySelector('.digit-wrap');
                freqDigit?.focus();
                break;
            }
            case '?':
                showHelp = !showHelp;
                break;
        }
    }

    onMount(() => {
        window.addEventListener('keydown', handleKeydown);
    });

    onDestroy(() => {
        window.removeEventListener('keydown', handleKeydown);
    });
</script>

{#if $connectionState !== 'connected'}
    <ConnectionSettings />
{/if}

{#if !$deviceConnected}
    <div class="device-error-banner">
        <span class="device-error-icon">⚠</span>
        <span>RTL-SDR device disconnected{$deviceError ? ': ' + $deviceError : ''}. Reconnecting...</span>
    </div>
{/if}

<!-- Keyboard shortcut help modal -->
{#if showHelp}
    <!-- svelte-ignore a11y-click-events-have-key-events -->
    <!-- svelte-ignore a11y-no-static-element-interactions -->
    <div class="help-overlay" on:click={() => showHelp = false}>
        <div class="help-card" on:click|stopPropagation>
            <div class="help-header">
                <span class="help-title">KEYBOARD SHORTCUTS</span>
                <button class="help-close" on:click={() => showHelp = false}>✕</button>
            </div>
            <table class="help-table">
                <tbody>
                    <tr><td class="key">↑ / ↓</td>      <td>Tune ±1 step</td></tr>
                    <tr><td class="key">PgUp / PgDn</td> <td>Tune ±10 steps</td></tr>
                    <tr><td class="key">[ / ]</td>       <td>Decrease / increase step size</td></tr>
                    <tr><td class="key">B</td>            <td>Toggle band plan overlay</td></tr>
                    <tr><td class="key">S</td>            <td>Save bookmark at current frequency</td></tr>
                    <tr><td class="key">Esc</td>          <td>Dismiss dialogs / focus display</td></tr>
                    <tr><td class="key">?</td>            <td>Show / hide this reference</td></tr>
                    <tr><td class="key">Click spectrum</td><td>Tune to frequency under cursor</td></tr>
                    <tr><td class="key">Scroll spectrum</td><td>Tune ±1 step</td></tr>
                    <tr><td class="key">Digit scroll</td><td>Increment / decrement that digit</td></tr>
                </tbody>
            </table>
        </div>
    </div>
{/if}

<div class="app">
    <Controls />

    <div class="main-area">
        <!-- Spectrum + Waterfall column -->
        <div class="display">
            <div class="spectrum-area">
                <SpectrumOverlay height={SPECTRUM_HEIGHT} />
                <BandPlan height={SPECTRUM_HEIGHT} />
                <SignalOverlay height={SPECTRUM_HEIGHT} />
                <AnomalyHighlight height={SPECTRUM_HEIGHT} />
            </div>
            <Waterfall height={400} />
        </div>

        <!-- Collapsible bookmark sidebar -->
        <BookmarkPanel />
    </div>

    <div class="ai-wrap">
        <AnomalyPanel />
    </div>
</div>

<!-- Signal detail popover (position:fixed, rendered at root) -->
<SignalPopover />

<!-- Help hint -->
<div class="help-hint" title="Keyboard shortcuts (?)">?</div>

<style>
    .app {
        height: 100vh;
        display: flex;
        flex-direction: column;
        background: #0a0c0f;
        overflow: hidden;
    }

    /* Main area: display + bookmark sidebar, side by side */
    .main-area {
        flex: 1;
        display: flex;
        flex-direction: row;
        overflow: hidden;
        min-height: 0;
    }

    /* SDR display column: spectrum + waterfall stacked */
    .display {
        flex: 1;
        display: flex;
        flex-direction: column;
        overflow: hidden;
        min-width: 0;
        min-height: 0;
    }

    /* Wrapper for spectrum + band plan overlay */
    .spectrum-area {
        position: relative;
        flex-shrink: 0;
        height: 180px;
    }

    /* Waterfall fills remaining space */
    .display :global(.waterfall-wrap) {
        flex: 1;
        height: unset !important;
    }

    .display :global(.waterfall-wrap canvas) {
        height: 100%;
    }

    .ai-wrap {
        height: 110px;
        flex-shrink: 0;
    }

    /* ── Device error banner ───────────────────────────────────────── */
    .device-error-banner {
        position: fixed;
        top: 0;
        left: 0;
        right: 0;
        z-index: 300;
        display: flex;
        align-items: center;
        justify-content: center;
        gap: 10px;
        padding: 10px 20px;
        background: #b45309;
        color: #fef3c7;
        font-family: 'JetBrains Mono', monospace;
        font-size: 13px;
        animation: pulse-opacity 2s ease-in-out infinite;
    }

    .device-error-icon {
        font-size: 16px;
    }

    @keyframes pulse-opacity {
        0%, 100% { opacity: 1; }
        50%       { opacity: 0.7; }
    }

    /* ── Help modal ────────────────────────────────────────────────── */
    .help-overlay {
        position: fixed;
        inset: 0;
        background: rgba(10, 12, 15, 0.80);
        display: flex;
        align-items: center;
        justify-content: center;
        z-index: 200;
        backdrop-filter: blur(2px);
    }

    .help-card {
        background: #111318;
        border: 1px solid #1e2530;
        padding: 24px 28px;
        min-width: 360px;
        max-width: 480px;
    }

    .help-header {
        display: flex;
        align-items: center;
        justify-content: space-between;
        margin-bottom: 16px;
    }

    .help-title {
        font-family: 'JetBrains Mono', monospace;
        font-size: 11px;
        letter-spacing: 0.1em;
        color: #00e5cc;
    }

    .help-close {
        background: transparent;
        border: 1px solid #1e2530;
        color: #8a9bb0;
        width: 22px;
        height: 22px;
        font-size: 11px;
        cursor: pointer;
        display: flex;
        align-items: center;
        justify-content: center;
        padding: 0;
        transition: color 0.1s, border-color 0.1s;
    }

    .help-close:hover { color: #ff4040; border-color: #ff4040; }

    .help-table {
        width: 100%;
        border-collapse: collapse;
    }

    .help-table td {
        padding: 5px 4px;
        font-size: 12px;
        color: #8a9bb0;
        border-bottom: 1px solid rgba(30, 37, 48, 0.5);
        vertical-align: middle;
    }

    .help-table .key {
        font-family: 'JetBrains Mono', monospace;
        font-size: 11px;
        color: #e8edf5;
        white-space: nowrap;
        padding-right: 16px;
        min-width: 130px;
    }

    /* ── Help hint (always-visible corner badge) ───────────────────── */
    .help-hint {
        position: fixed;
        bottom: 114px;  /* above ai-wrap */
        right: 28px;
        width: 22px;
        height: 22px;
        font-family: 'JetBrains Mono', monospace;
        font-size: 13px;
        color: #8a9bb0;
        border: 1px solid #1e2530;
        display: flex;
        align-items: center;
        justify-content: center;
        cursor: pointer;
        background: #111318;
        z-index: 50;
        transition: color 0.1s, border-color 0.1s;
        pointer-events: none;   /* keyboard only — prevents accidental clicks */
        opacity: 0.5;
    }
</style>
