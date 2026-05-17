<script>
    import { exportUrl } from './sidecar.js';
    export let storeName;  // 'bookmarks' | 'signal-log' | 'anomaly-log' | 'hint-log'
    export let format;     // 'csv' | 'json'
</script>

<button class="export-btn" on:click={() => window.open(exportUrl(`/export/${storeName}/${format}`), '_blank')}>
    {format.toUpperCase()}
</button>

<style>
    .export-btn {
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

    .export-btn:hover {
        color: #00e5cc;
        border-color: #00e5cc;
    }
</style>
