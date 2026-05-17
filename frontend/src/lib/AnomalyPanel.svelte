<script>
    import { anomalyEvents, baselineReady, baselineProgress, clearAnomalyEvents } from '../stores/anomaly.js';
    import { tune } from '../stores/sdr.js';

    const EVENT_META = {
        new_signal:  { icon: '🔴', color: '#ef5350', label: 'NEW SIGNAL' },
        signal_lost: { icon: '🔵', color: '#4fc3f7', label: 'SIGNAL LOST' },
        power_spike: { icon: '🟡', color: '#ffb300', label: 'POWER SPIKE' },
        wideband:    { icon: '🟠', color: '#ff7043', label: 'WIDEBAND' },
    };

    function metaFor(event_type) {
        return EVENT_META[event_type] ?? { icon: '⚪', color: '#8a9bb0', label: event_type.toUpperCase() };
    }

    function handleEventClick(event) {
        if (event.affected_freq_start_hz != null && event.affected_freq_end_hz != null) {
            const midHz = (event.affected_freq_start_hz + event.affected_freq_end_hz) / 2;
            tune(midHz);
        }
    }

    function formatScore(score) {
        return score.toFixed(2);
    }

    function formatFreqMhz(hz) {
        return (hz / 1e6).toFixed(3) + ' MHz';
    }
</script>

<div class="anomaly-panel">
    <div class="anomaly-header">
        <span class="anomaly-title">ANOMALY DETECTION</span>

        <div class="baseline-status">
            {#if $baselineReady}
                <span class="monitoring-dot"></span>
                <span class="monitoring-label">MONITORING</span>
            {:else}
                <span class="progress-label">Baseline: {$baselineProgress}%</span>
                <div class="progress-track">
                    <div class="progress-fill" style="width: {$baselineProgress}%">
                        <div class="progress-shimmer"></div>
                    </div>
                </div>
            {/if}
        </div>

        <button class="clear-btn" on:click={clearAnomalyEvents} title="Clear anomaly log">
            CLEAR
        </button>
    </div>

    <div class="anomaly-feed">
        {#if $anomalyEvents.length === 0}
            <div class="empty-state">Monitoring... no anomalies detected</div>
        {:else}
            {#each $anomalyEvents as event (event.id)}
                <!-- svelte-ignore a11y-click-events-have-key-events -->
                <!-- svelte-ignore a11y-no-static-element-interactions -->
                <div
                    class="anomaly-row"
                    on:click={() => handleEventClick(event)}
                    title="Click to tune to this frequency"
                >
                    <span class="event-time">{event.receivedAt}</span>
                    <span class="event-icon">{metaFor(event.event_type).icon}</span>
                    <span class="event-type" style="color: {metaFor(event.event_type).color}">
                        {metaFor(event.event_type).label}
                    </span>
                    <span class="event-freq">
                        {#if event.affected_freq_start_hz != null}
                            {formatFreqMhz((event.affected_freq_start_hz + (event.affected_freq_end_hz ?? event.affected_freq_start_hz)) / 2)}
                        {/if}
                    </span>
                    <span class="event-score">score: {formatScore(event.anomaly_score)}</span>
                </div>
            {/each}
        {/if}
    </div>
</div>

<style>
    .anomaly-panel {
        height: 100%;
        background: #111318;
        border-top: 1px solid #1e2530;
        display: flex;
        flex-direction: column;
        padding: 6px 16px 6px;
        overflow: hidden;
        font-family: 'JetBrains Mono', monospace;
    }

    .anomaly-header {
        display: flex;
        align-items: center;
        gap: 12px;
        margin-bottom: 5px;
        flex-shrink: 0;
    }

    .anomaly-title {
        font-size: 10px;
        letter-spacing: 0.1em;
        color: #00e5cc;
        white-space: nowrap;
    }

    /* Baseline progress */
    .baseline-status {
        display: flex;
        align-items: center;
        gap: 6px;
        flex: 1;
    }

    .progress-label {
        font-size: 10px;
        color: #8a9bb0;
        white-space: nowrap;
    }

    .progress-track {
        flex: 1;
        max-width: 120px;
        height: 4px;
        background: #1e2530;
        border-radius: 2px;
        overflow: hidden;
    }

    .progress-fill {
        height: 100%;
        background: #00e5cc;
        border-radius: 2px;
        position: relative;
        transition: width 0.4s ease;
        overflow: hidden;
    }

    .progress-shimmer {
        position: absolute;
        inset: 0;
        background: linear-gradient(
            90deg,
            transparent 0%,
            rgba(255,255,255,0.3) 50%,
            transparent 100%
        );
        animation: shimmer 1.4s ease-in-out infinite;
    }

    @keyframes shimmer {
        0%   { transform: translateX(-100%); }
        100% { transform: translateX(200%); }
    }

    /* Monitoring indicator */
    .monitoring-dot {
        display: inline-block;
        width: 6px;
        height: 6px;
        border-radius: 50%;
        background: #00c853;
        box-shadow: 0 0 6px #00c853;
        animation: pulse-dot 2s ease-in-out infinite;
    }

    @keyframes pulse-dot {
        0%, 100% { opacity: 1; }
        50%       { opacity: 0.4; }
    }

    .monitoring-label {
        font-size: 10px;
        color: #00c853;
        letter-spacing: 0.08em;
    }

    /* Clear button */
    .clear-btn {
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        letter-spacing: 0.08em;
        color: #8a9bb0;
        background: transparent;
        border: 1px solid #1e2530;
        padding: 2px 8px;
        cursor: pointer;
        white-space: nowrap;
        transition: color 0.15s, border-color 0.15s;
    }

    .clear-btn:hover {
        color: #e8edf5;
        border-color: #8a9bb0;
    }

    /* Feed */
    .anomaly-feed {
        flex: 1;
        overflow-y: auto;
        display: flex;
        flex-direction: column;
        gap: 2px;
    }

    .anomaly-feed::-webkit-scrollbar { width: 4px; }
    .anomaly-feed::-webkit-scrollbar-track { background: transparent; }
    .anomaly-feed::-webkit-scrollbar-thumb { background: #1e2530; border-radius: 2px; }

    .empty-state {
        font-size: 11px;
        color: #8a9bb0;
        padding: 4px 0;
        font-style: italic;
    }

    .anomaly-row {
        display: flex;
        align-items: center;
        gap: 8px;
        padding: 2px 6px;
        border-radius: 2px;
        cursor: pointer;
        transition: background 0.1s;
    }

    .anomaly-row:hover {
        background: rgba(255,255,255,0.03);
    }

    .event-time {
        font-size: 10px;
        color: #4a5568;
        white-space: nowrap;
        min-width: 65px;
    }

    .event-icon {
        font-size: 11px;
        line-height: 1;
    }

    .event-type {
        font-size: 10px;
        letter-spacing: 0.06em;
        min-width: 90px;
        white-space: nowrap;
    }

    .event-freq {
        font-size: 10px;
        color: #c8d3e0;
        flex: 1;
        white-space: nowrap;
    }

    .event-score {
        font-size: 10px;
        color: #4a5568;
        white-space: nowrap;
    }
</style>
