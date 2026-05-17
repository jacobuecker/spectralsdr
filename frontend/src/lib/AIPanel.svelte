<script>
    import HintDisplay from './HintDisplay.svelte';
    import AskAIInput from './AskAIInput.svelte';
    import { hintSource, hintState, clearHint } from '../stores/hints.js';
</script>

<div class="ai-panel">
    <!-- Header -->
    <div class="ai-header">
        <span class="ai-title">🤖 AI SIGNAL ANALYSIS</span>
        <div class="ai-header-right">
            <!-- Backend badge -->
            <span class="backend-badge" class:ollama={$hintSource === 'ollama'} class:claude={$hintSource === 'claude'}>
                {#if $hintSource === 'ollama'}
                    <span class="badge-dot">●</span> ollama
                {:else if $hintSource === 'claude'}
                    <span class="badge-dot">●</span> claude
                {:else if $hintSource === 'error'}
                    <span class="badge-dot badge-error">●</span> error
                {:else if $hintState !== 'idle'}
                    <span class="badge-dot badge-thinking">●</span> thinking…
                {:else}
                    <span class="badge-dot badge-idle">●</span> ready
                {/if}
            </span>
            {#if $hintState !== 'idle'}
                <button class="clear-header-btn" on:click={clearHint} title="Clear hint">CLEAR</button>
            {/if}
        </div>
    </div>

    <!-- Body: spinner / rendered markdown / idle prompt -->
    <div class="ai-body">
        <HintDisplay />
    </div>

    <!-- Footer: freeform question input -->
    <AskAIInput />
</div>

<style>
    .ai-panel {
        flex-shrink: 0;
        height: 100%;
        background: #111318;
        border-top: 1px solid #1e2530;
        display: flex;
        flex-direction: column;
        padding: 8px 14px 8px;
        overflow: hidden;
    }

    .ai-header {
        display: flex;
        align-items: center;
        justify-content: space-between;
        margin-bottom: 6px;
        flex-shrink: 0;
    }

    .ai-title {
        font-family: 'JetBrains Mono', monospace;
        font-size: 10px;
        letter-spacing: 0.1em;
        color: #00e5cc;
    }

    .ai-header-right {
        display: flex;
        align-items: center;
        gap: 8px;
    }

    /* Backend indicator badge */
    .backend-badge {
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        letter-spacing: 0.06em;
        color: #8a9bb0;
        display: flex;
        align-items: center;
        gap: 4px;
    }

    .backend-badge.ollama .badge-dot { color: #00c853; }
    .backend-badge.claude  .badge-dot { color: #ffb300; }

    .badge-dot      { font-size: 10px; color: #8a9bb0; }
    .badge-error    { color: #ff4040 !important; }
    .badge-thinking { color: #00e5cc !important; animation: pulse-dot 1s ease-in-out infinite; }
    .badge-idle     { color: #2a3a4a !important; }

    @keyframes pulse-dot {
        0%, 100% { opacity: 0.4; }
        50%       { opacity: 1; }
    }

    .clear-header-btn {
        background: transparent;
        border: 1px solid #1e2530;
        color: #8a9bb0;
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        letter-spacing: 0.08em;
        padding: 2px 7px;
        cursor: pointer;
        transition: color 0.15s, border-color 0.15s;
    }

    .clear-header-btn:hover {
        color: #e8edf5;
        border-color: #8a9bb0;
    }

    /* Body takes remaining height; HintDisplay scrolls internally */
    .ai-body {
        flex: 1;
        display: flex;
        flex-direction: column;
        overflow: hidden;
        min-height: 0;
    }
</style>
