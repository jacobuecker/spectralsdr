<script>
    import { serverHost, serverPort, connectionState, connectionError, connect } from '../stores/sdr.js';

    let host      = 'localhost';
    let port      = 7373;
    let sidecarUrl = localStorage.getItem('spectral_sidecar_url') ?? 'http://localhost:8080';

    // Keep SDR host/port stores in sync
    $: serverHost.set(host);
    $: serverPort.set(port);

    function onConnect() {
        localStorage.setItem('spectral_sidecar_url', sidecarUrl.trim() || 'http://localhost:8080');
        connect();
    }

    function onKeydown(e) {
        if (e.key === 'Enter') onConnect();
    }
</script>

<div class="overlay">
    <div class="card">
        <div class="wordmark">
            <span class="w-spectral">SPECTRAL</span><span class="w-sdr">SDR</span>
        </div>
        <p class="tagline">Web-based Software Defined Radio</p>

        <div class="field">
            <label for="host">HOST</label>
            <input
                id="host"
                type="text"
                placeholder="localhost"
                bind:value={host}
                on:keydown={onKeydown}
            />
        </div>

        <div class="field">
            <label for="port">PORT</label>
            <input
                id="port"
                type="number"
                placeholder="7373"
                bind:value={port}
                on:keydown={onKeydown}
            />
        </div>

        <div class="section-label">AI SIDECAR</div>

        <div class="field">
            <label for="sidecar">URL</label>
            <input
                id="sidecar"
                type="text"
                placeholder="http://localhost:8080"
                bind:value={sidecarUrl}
                on:keydown={onKeydown}
            />
        </div>

        {#if $connectionError}
            <p class="error">{$connectionError}</p>
        {/if}

        <button
            class="connect-btn"
            on:click={onConnect}
            disabled={$connectionState === 'connecting'}
        >
            {$connectionState === 'connecting' ? 'CONNECTING…' : 'CONNECT'}
        </button>

        <p class="hint">
            Enter the IP address of your SpectralSDR server.<br />
            Default port: <span class="hl">7373</span>
        </p>
    </div>
</div>

<style>
    .overlay {
        position: fixed;
        inset: 0;
        background: rgba(10, 12, 15, 0.92);
        display: flex;
        align-items: center;
        justify-content: center;
        z-index: 100;
        backdrop-filter: blur(2px);
    }

    .card {
        background: #111318;
        border: 1px solid #1e2530;
        padding: 36px 40px;
        width: 340px;
        display: flex;
        flex-direction: column;
        gap: 14px;
    }

    .wordmark {
        font-family: 'JetBrains Mono', monospace;
        font-size: 26px;
        font-weight: 500;
        letter-spacing: 0.06em;
        margin-bottom: 2px;
    }

    .w-spectral { color: #00e5cc; }
    .w-sdr      { color: #e8edf5; }

    .tagline {
        font-family: 'DM Sans', sans-serif;
        font-size: 12px;
        color: #8a9bb0;
        margin-top: -8px;
    }

    .field {
        display: flex;
        flex-direction: column;
        gap: 4px;
    }

    .field label {
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        letter-spacing: 0.1em;
        color: #8a9bb0;
    }

    .field input {
        padding: 7px 10px;
        font-size: 14px;
        width: 100%;
    }

    .error {
        font-family: 'JetBrains Mono', monospace;
        font-size: 11px;
        color: #ffb300;
        background: rgba(255, 179, 0, 0.08);
        border: 1px solid rgba(255, 179, 0, 0.25);
        padding: 6px 8px;
    }

    .connect-btn {
        width: 100%;
        padding: 10px;
        font-family: 'JetBrains Mono', monospace;
        font-size: 13px;
        letter-spacing: 0.12em;
        color: #0a0c0f;
        background: #00e5cc;
        border: none;
        cursor: pointer;
        transition: opacity 0.15s, background 0.15s;
    }

    .connect-btn:hover:not(:disabled)  { background: #00ccb4; }
    .connect-btn:disabled              { opacity: 0.5; cursor: not-allowed; }

    .hint {
        font-size: 11px;
        color: #8a9bb0;
        line-height: 1.6;
        text-align: center;
    }

    .hl { color: #00e5cc; font-family: 'JetBrains Mono', monospace; }

    .section-label {
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        letter-spacing: 0.15em;
        color: #4a5568;
        margin-top: 4px;
        padding-top: 10px;
        border-top: 1px solid #1e2530;
    }
</style>
