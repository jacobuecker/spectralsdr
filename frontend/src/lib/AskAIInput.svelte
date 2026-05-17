<script>
    import { sendCommand, sdrStatus } from '../stores/sdr.js';
    import { hintState } from '../stores/hints.js';
    import { get } from 'svelte/store';

    let question = '';

    function submit() {
        const q = question.trim();
        if (!q || $hintState === 'thinking') return;

        const status = get(sdrStatus);
        sendCommand({
            cmd:           'get_hint',
            modulation:    'unknown',
            confidence:    0,
            center_freq_hz: status?.center_freq ?? 100e6,
            user_question: q,
        });
        question = '';
    }

    $: disabled = $hintState === 'thinking';
    $: submitDisabled = disabled || !question.trim();
</script>

<div class="ask-row">
    <input
        class="ask-input"
        bind:value={question}
        placeholder="Ask anything about the spectrum…"
        disabled={disabled}
        on:keydown={e => e.key === 'Enter' && submit()}
    />
    <button
        class="ask-btn"
        on:click={submit}
        disabled={submitDisabled}
        title="Send question"
    >ASK →</button>
</div>

<style>
    .ask-row {
        display: flex;
        gap: 6px;
        padding-top: 6px;
        border-top: 1px solid #1e2530;
        margin-top: 4px;
        flex-shrink: 0;
    }

    .ask-input {
        flex: 1;
        background: #0a0c0f;
        border: 1px solid #1e2530;
        color: #e8edf5;
        font-family: 'JetBrains Mono', monospace;
        font-size: 10px;
        padding: 5px 8px;
        outline: none;
        transition: border-color 0.15s;
    }

    .ask-input::placeholder {
        color: #3a4a5a;
    }

    .ask-input:focus {
        border-color: #00e5cc;
    }

    .ask-input:disabled {
        opacity: 0.4;
        cursor: not-allowed;
    }

    .ask-btn {
        background: transparent;
        border: 1px solid #1e2530;
        color: #00e5cc;
        font-family: 'JetBrains Mono', monospace;
        font-size: 10px;
        letter-spacing: 0.08em;
        padding: 5px 12px;
        cursor: pointer;
        white-space: nowrap;
        transition: background 0.15s, border-color 0.15s;
    }

    .ask-btn:hover:not(:disabled) {
        background: rgba(0, 229, 204, 0.08);
        border-color: #00e5cc;
    }

    .ask-btn:disabled {
        opacity: 0.35;
        cursor: not-allowed;
    }
</style>
