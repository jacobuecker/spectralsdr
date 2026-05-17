<script>
    import { marked } from 'marked';
    import { hintText, hintState, hintSource, clearHint } from '../stores/hints.js';

    // Spinner animation
    const SPINNER_FRAMES = ['⠋','⠙','⠹','⠸','⠼','⠴','⠦','⠧','⠇','⠏'];
    let spinnerIdx = 0;
    let spinnerChar = SPINNER_FRAMES[0];
    let spinnerTimer = null;

    $: if ($hintState === 'thinking') {
        if (!spinnerTimer) {
            spinnerTimer = setInterval(() => {
                spinnerIdx = (spinnerIdx + 1) % SPINNER_FRAMES.length;
                spinnerChar = SPINNER_FRAMES[spinnerIdx];
            }, 80);
        }
    } else {
        if (spinnerTimer) {
            clearInterval(spinnerTimer);
            spinnerTimer = null;
        }
    }

    $: renderedHtml = $hintText ? marked.parse($hintText) : '';
</script>

{#if $hintState === 'thinking'}
    <div class="thinking">
        <span class="spinner">{spinnerChar}</span>
        <span class="thinking-text">Analyzing signal…</span>
    </div>

{:else if $hintState === 'ready' || $hintState === 'error'}
    <div class="hint-scroll">
        <div class="hint-content" id="hint-html">
            {@html renderedHtml}
        </div>
    </div>
    <div class="source-row">
        <span class="source-label">
            {#if $hintSource === 'ollama'}
                <span class="dot dot-ollama">●</span> ollama
            {:else if $hintSource === 'claude'}
                <span class="dot dot-claude">●</span> claude
            {:else if $hintSource === 'error'}
                <span class="dot dot-error">●</span> error
            {:else}
                <span class="dot dot-unknown">●</span> {$hintSource}
            {/if}
        </span>
        <button class="clear-btn" on:click={clearHint}>Clear</button>
    </div>

{:else}
    <div class="idle-prompt">
        Select a signal and click <strong>Ask AI</strong>, or type a question below.
    </div>
{/if}

<style>
    .thinking {
        display: flex;
        align-items: center;
        gap: 8px;
        padding: 8px 0;
        color: #8a9bb0;
        font-family: 'JetBrains Mono', monospace;
        font-size: 11px;
    }

    .spinner {
        font-size: 14px;
        color: #00e5cc;
        display: inline-block;
        width: 16px;
    }

    .thinking-text {
        animation: pulse-opacity 1.4s ease-in-out infinite;
    }

    @keyframes pulse-opacity {
        0%, 100% { opacity: 0.5; }
        50%       { opacity: 1; }
    }

    .hint-scroll {
        flex: 1;
        overflow-y: auto;
        overflow-x: hidden;
        scrollbar-width: thin;
        scrollbar-color: #1e2530 transparent;
    }

    .hint-content {
        font-family: 'JetBrains Mono', monospace;
        font-size: 11px;
        line-height: 1.6;
        color: #c8d4e0;
        padding-right: 4px;
    }

    /* Markdown heading styles */
    .hint-content :global(h1),
    .hint-content :global(h2) {
        font-size: 12px;
        color: #00e5cc;
        letter-spacing: 0.06em;
        margin: 10px 0 4px;
        padding-bottom: 3px;
        border-bottom: 1px solid #1e2530;
    }

    .hint-content :global(h3),
    .hint-content :global(h4) {
        font-size: 11px;
        color: #00e5cc;
        margin: 8px 0 3px;
    }

    .hint-content :global(p) {
        margin: 4px 0;
    }

    .hint-content :global(strong) {
        color: #e8edf5;
    }

    .hint-content :global(em) {
        color: #a0b0c0;
    }

    .hint-content :global(ul),
    .hint-content :global(ol) {
        margin: 4px 0;
        padding-left: 18px;
    }

    .hint-content :global(li) {
        margin: 2px 0;
    }

    /* Inline code */
    .hint-content :global(code) {
        background: #1e2530;
        color: #ffb300;
        padding: 1px 4px;
        border-radius: 2px;
        font-size: 10px;
    }

    /* Code blocks */
    .hint-content :global(pre) {
        background: #060a09;
        border: 1px solid #1e2530;
        border-left: 2px solid #00e5cc;
        padding: 8px 10px;
        margin: 6px 0;
        overflow-x: auto;
        border-radius: 2px;
    }

    .hint-content :global(pre code) {
        background: transparent;
        color: #00e5cc;
        padding: 0;
        font-size: 10px;
    }

    .hint-content :global(blockquote) {
        border-left: 2px solid #1e2530;
        margin: 4px 0;
        padding-left: 10px;
        color: #8a9bb0;
    }

    .hint-content :global(hr) {
        border: none;
        border-top: 1px solid #1e2530;
        margin: 8px 0;
    }

    .source-row {
        display: flex;
        align-items: center;
        justify-content: space-between;
        padding-top: 5px;
        border-top: 1px solid #1e2530;
        margin-top: 4px;
        flex-shrink: 0;
    }

    .source-label {
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        color: #8a9bb0;
        letter-spacing: 0.06em;
        display: flex;
        align-items: center;
        gap: 4px;
    }

    .dot { font-size: 10px; }
    .dot-ollama  { color: #00c853; }
    .dot-claude  { color: #ffb300; }
    .dot-error   { color: #ff4040; }
    .dot-unknown { color: #8a9bb0; }

    .clear-btn {
        background: transparent;
        border: 1px solid #1e2530;
        color: #8a9bb0;
        font-family: 'JetBrains Mono', monospace;
        font-size: 9px;
        padding: 2px 8px;
        cursor: pointer;
        transition: color 0.15s, border-color 0.15s;
    }

    .clear-btn:hover {
        color: #e8edf5;
        border-color: #8a9bb0;
    }

    .idle-prompt {
        flex: 1;
        display: flex;
        align-items: center;
        font-family: 'JetBrains Mono', monospace;
        font-size: 11px;
        color: #8a9bb0;
        padding: 4px 0;
    }

    .idle-prompt :global(strong) {
        color: #00e5cc;
    }
</style>
