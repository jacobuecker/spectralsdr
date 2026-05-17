<script>
    import { onMount, onDestroy } from 'svelte';
    import { signalLogEntries, signalLogTotal, signalLogLoading,
             fetchSignalLog, clearSignalLog } from '../stores/signalLog.js';
    import { tune } from '../stores/sdr.js';
    import { modulationColor } from '../utils/modulation.js';
    import ExportButton from './ExportButton.svelte';

    const PAGE_SIZE = 50;
    let page = 0;
    let pollTimer;

    $: totalPages = Math.max(1, Math.ceil($signalLogTotal / PAGE_SIZE));

    function formatTime(iso) {
        if (!iso) return '—';
        const d = new Date(iso);
        return d.toLocaleTimeString([], { hour12: false });
    }

    function formatFreq(hz) {
        if (hz == null) return '—';
        const mhz = hz / 1e6;
        return mhz >= 1000
            ? (mhz / 1000).toFixed(3) + ' GHz'
            : mhz.toFixed(3) + ' MHz';
    }

    function goPage(delta) {
        const next = page + delta;
        if (next < 0 || next >= totalPages) return;
        page = next;
        fetchSignalLog(page);
    }

    async function handleClear() {
        await clearSignalLog();
        page = 0;
    }

    function tuneRow(entry) {
        if (entry.freq_hz) tune(entry.freq_hz);
    }

    onMount(() => {
        fetchSignalLog(page);
        pollTimer = setInterval(() => fetchSignalLog(page), 10000);
    });

    onDestroy(() => {
        clearInterval(pollTimer);
    });
</script>

<div class="log-panel">
    <div class="log-header">
        <span class="log-title">SIGNAL LOG</span>
        <div class="log-actions">
            <ExportButton storeName="signal-log" format="csv" />
            <ExportButton storeName="signal-log" format="json" />
            <button class="clear-btn" on:click={handleClear} title="Clear all logged signals">
                CLEAR
            </button>
        </div>
    </div>

    <div class="table-wrap">
        <table class="log-table">
            <thead>
                <tr>
                    <th>TIME</th>
                    <th>FREQUENCY</th>
                    <th>MOD</th>
                    <th>CONFIDENCE</th>
                </tr>
            </thead>
            <tbody>
                {#if $signalLogLoading && $signalLogEntries.length === 0}
                    <tr><td colspan="4" class="empty-cell">Loading…</td></tr>
                {:else if $signalLogEntries.length === 0}
                    <tr><td colspan="4" class="empty-cell">No signals logged yet</td></tr>
                {:else}
                    {#each $signalLogEntries as entry (entry.id)}
                        <!-- svelte-ignore a11y-click-events-have-key-events -->
                        <!-- svelte-ignore a11y-no-interactive-element-to-noninteractive-role -->
                        <tr class="log-row" on:click={() => tuneRow(entry)} title="Tune to {formatFreq(entry.freq_hz)}">
                            <td class="cell-time">{formatTime(entry.created_at)}</td>
                            <td class="cell-freq">{formatFreq(entry.freq_hz)}</td>
                            <td class="cell-mod" style="color: {modulationColor(entry.modulation)}">{entry.modulation}</td>
                            <td class="cell-conf">
                                <div class="conf-bar-wrap">
                                    <div class="conf-bar" style="width: {(entry.confidence * 100).toFixed(0)}%; background: {modulationColor(entry.modulation)}"></div>
                                </div>
                                <span class="conf-pct">{(entry.confidence * 100).toFixed(0)}%</span>
                            </td>
                        </tr>
                    {/each}
                {/if}
            </tbody>
        </table>
    </div>

    <div class="log-footer">
        <span class="log-count">
            {#if $signalLogTotal > 0}
                Showing {page * PAGE_SIZE + 1}–{Math.min((page + 1) * PAGE_SIZE, $signalLogTotal)} of {$signalLogTotal}
            {:else}
                No entries
            {/if}
        </span>
        <div class="pagination">
            <button class="page-btn" on:click={() => goPage(-1)} disabled={page === 0}>◀</button>
            <span class="page-info">{page + 1} / {totalPages}</span>
            <button class="page-btn" on:click={() => goPage(+1)} disabled={page >= totalPages - 1}>▶</button>
        </div>
    </div>
</div>

<style>
    .log-panel {
        display: flex;
        flex-direction: column;
        height: 100%;
        overflow: hidden;
    }

    .log-header {
        display: flex;
        align-items: center;
        justify-content: space-between;
        padding: 5px 8px 4px;
        border-bottom: 1px solid #1e2530;
        flex-shrink: 0;
        gap: 4px;
    }

    .log-title {
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        letter-spacing: 0.1em;
        color: #8a9bb0;
        white-space: nowrap;
    }

    .log-actions {
        display: flex;
        align-items: center;
        gap: 4px;
    }

    .clear-btn {
        padding: 2px 6px;
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        letter-spacing: 0.08em;
        background: transparent;
        border: 1px solid #1e2530;
        color: #8a9bb0;
        cursor: pointer;
        transition: color 0.1s, border-color 0.1s;
    }

    .clear-btn:hover {
        color: #ff4040;
        border-color: #ff4040;
    }

    .table-wrap {
        flex: 1;
        overflow-y: auto;
        min-height: 0;
    }

    .table-wrap::-webkit-scrollbar { width: 3px; }
    .table-wrap::-webkit-scrollbar-track { background: transparent; }
    .table-wrap::-webkit-scrollbar-thumb { background: #1e2530; }

    .log-table {
        width: 100%;
        border-collapse: collapse;
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
    }

    .log-table thead th {
        position: sticky;
        top: 0;
        background: #0d1016;
        color: #4a5568;
        font-size: 8px;
        letter-spacing: 0.08em;
        padding: 3px 6px;
        text-align: left;
        border-bottom: 1px solid #1e2530;
        white-space: nowrap;
    }

    .log-row {
        cursor: pointer;
        transition: background 0.1s;
        border-bottom: 1px solid rgba(30, 37, 48, 0.4);
    }

    .log-row:hover {
        background: rgba(0, 229, 204, 0.04);
    }

    .log-row td {
        padding: 3px 6px;
        vertical-align: middle;
        white-space: nowrap;
    }

    .cell-time {
        color: #4a5568;
    }

    .cell-freq {
        color: #00e5cc;
    }

    .cell-mod {
        font-size: 9px;
        font-weight: 500;
    }

    .cell-conf {
        display: flex;
        align-items: center;
        gap: 4px;
    }

    .conf-bar-wrap {
        width: 40px;
        height: 4px;
        background: rgba(255,255,255,0.08);
        flex-shrink: 0;
    }

    .conf-bar {
        height: 100%;
        opacity: 0.7;
    }

    .conf-pct {
        color: #8a9bb0;
        min-width: 26px;
    }

    .empty-cell {
        text-align: center;
        color: #4a5568;
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        padding: 20px 0;
    }

    .log-footer {
        display: flex;
        align-items: center;
        justify-content: space-between;
        padding: 4px 8px;
        border-top: 1px solid #1e2530;
        flex-shrink: 0;
    }

    .log-count {
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        color: #4a5568;
    }

    .pagination {
        display: flex;
        align-items: center;
        gap: 4px;
    }

    .page-btn {
        width: 18px;
        height: 16px;
        padding: 0;
        font-size: 8px;
        background: transparent;
        border: 1px solid #1e2530;
        color: #8a9bb0;
        cursor: pointer;
        display: flex;
        align-items: center;
        justify-content: center;
        transition: color 0.1s, border-color 0.1s;
    }

    .page-btn:hover:not(:disabled) {
        color: #00e5cc;
        border-color: #00e5cc;
    }

    .page-btn:disabled {
        opacity: 0.3;
        cursor: not-allowed;
    }

    .page-info {
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        color: #8a9bb0;
        min-width: 32px;
        text-align: center;
    }
</style>
