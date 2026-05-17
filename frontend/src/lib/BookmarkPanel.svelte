<script>
    import { onMount } from 'svelte';
    import { bookmarks, bookmarksLoading, loadBookmarks,
             removeBookmark, recallBookmark, updateBookmark } from '../stores/sdr.js';
    import { formatFreq } from '../utils/frameParser.js';
    import ExportButton from './ExportButton.svelte';
    import SignalLogPanel from './SignalLogPanel.svelte';

    let expanded  = false;
    let activeTab = 'bookmarks';   // 'bookmarks' | 'log'
    let editingNoteId = null;
    let noteValue     = '';

    function toggle() { expanded = !expanded; }

    function recall(id) { recallBookmark(id); }
    async function remove(id) { await removeBookmark(id); }

    function startEditNote(bm) {
        editingNoteId = bm.id;
        noteValue = bm.note ?? '';
    }

    async function commitNote(id) {
        if (editingNoteId !== id) return;
        await updateBookmark(id, { note: noteValue });
        editingNoteId = null;
    }

    onMount(() => {
        loadBookmarks();
    });
</script>

<div class="bookmark-panel" class:expanded>

    <!-- Rotated expand/collapse tab -->
    <!-- svelte-ignore a11y-click-events-have-key-events -->
    <!-- svelte-ignore a11y-no-static-element-interactions -->
    <div class="tab" on:click={toggle} title="{expanded ? 'Collapse' : 'Expand'} sidebar">
        <span class="tab-label">{activeTab === 'log' ? 'LOG' : 'BOOKMARKS'}</span>
        <span class="tab-arrow">{expanded ? '▶' : '◀'}</span>
    </div>

    {#if expanded}
    <div class="panel-body">

        <!-- Tab switcher -->
        <div class="tab-row">
            <button
                class="tab-btn"
                class:active={activeTab === 'bookmarks'}
                on:click={() => activeTab = 'bookmarks'}
                title="Bookmarks"
            >☆ BM</button>
            <button
                class="tab-btn"
                class:active={activeTab === 'log'}
                on:click={() => activeTab = 'log'}
                title="Signal Log"
            >▤ LOG</button>
        </div>

        <!-- ── BOOKMARKS TAB ─────────────────────────────────────── -->
        {#if activeTab === 'bookmarks'}
        <div class="bm-tab-content">
            <div class="panel-header">
                <span class="panel-title">
                    BOOKMARKS
                    {#if $bookmarksLoading}<span class="loading-dot">…</span>{/if}
                </span>
                <span class="count">{$bookmarks.length}</span>
                <div class="export-row">
                    <ExportButton storeName="bookmarks" format="csv" />
                    <ExportButton storeName="bookmarks" format="json" />
                </div>
            </div>

            <div class="list">
                {#if $bookmarks.length === 0 && !$bookmarksLoading}
                    <div class="empty">
                        <span class="empty-icon">☆</span>
                        <span class="empty-text">No bookmarks yet</span>
                        <span class="empty-hint">Press S while tuned to save</span>
                    </div>
                {:else}
                    {#each $bookmarks as bm (bm.id)}
                        <div class="bookmark-item">
                            <div class="bm-info">
                                <span class="bm-freq">{formatFreq(bm.freq_hz)}</span>
                                {#if bm.label}
                                    <span class="bm-label">{bm.label}</span>
                                {/if}
                                {#if editingNoteId === bm.id}
                                    <!-- svelte-ignore a11y-autofocus -->
                                    <textarea
                                        class="note-editor"
                                        bind:value={noteValue}
                                        autofocus
                                        rows="2"
                                        on:blur={() => commitNote(bm.id)}
                                        on:keydown={(e) => e.key === 'Escape' && (editingNoteId = null)}
                                    ></textarea>
                                {:else if bm.note}
                                    <!-- svelte-ignore a11y-click-events-have-key-events -->
                                    <!-- svelte-ignore a11y-no-static-element-interactions -->
                                    <span class="bm-note" on:click={() => startEditNote(bm)} title="Click to edit note">{bm.note}</span>
                                {:else}
                                    <!-- svelte-ignore a11y-click-events-have-key-events -->
                                    <!-- svelte-ignore a11y-no-static-element-interactions -->
                                    <span class="bm-add-note" on:click={() => startEditNote(bm)} title="Add note">+ note</span>
                                {/if}
                            </div>
                            <div class="bm-actions">
                                <button
                                    class="bm-btn recall"
                                    on:click={() => recall(bm.id)}
                                    title="Tune to {formatFreq(bm.freq_hz)}"
                                >▶</button>
                                <button
                                    class="bm-btn del"
                                    on:click={() => remove(bm.id)}
                                    title="Delete bookmark"
                                >✕</button>
                            </div>
                        </div>
                    {/each}
                {/if}
            </div>
        </div>
        {/if}

        <!-- ── SIGNAL LOG TAB ────────────────────────────────────── -->
        {#if activeTab === 'log'}
        <div class="log-tab-content">
            <SignalLogPanel />
        </div>
        {/if}

    </div>
    {/if}
</div>

<style>
    .bookmark-panel {
        display: flex;
        flex-direction: row;
        align-items: stretch;
        background: #111318;
        border-left: 1px solid #1e2530;
        flex-shrink: 0;
        transition: width 0.2s ease;
        width: 24px;
        overflow: hidden;
        position: relative;
    }

    .bookmark-panel.expanded {
        width: 210px;
    }

    /* Rotated tab strip */
    .tab {
        width: 24px;
        flex-shrink: 0;
        display: flex;
        flex-direction: column;
        align-items: center;
        justify-content: center;
        gap: 6px;
        cursor: pointer;
        padding: 8px 0;
        background: #0d1016;
        border-right: 1px solid #1e2530;
        transition: background 0.1s;
    }

    .tab:hover { background: #161b22; }

    .tab-label {
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        letter-spacing: 0.15em;
        color: #8a9bb0;
        writing-mode: vertical-rl;
        text-orientation: mixed;
        transform: rotate(180deg);
        white-space: nowrap;
    }

    .tab-arrow {
        font-size: 8px;
        color: #8a9bb0;
    }

    .panel-body {
        flex: 1;
        display: flex;
        flex-direction: column;
        overflow: hidden;
        min-width: 0;
    }

    /* Tab row */
    .tab-row {
        display: flex;
        border-bottom: 1px solid #1e2530;
        flex-shrink: 0;
    }

    .tab-btn {
        flex: 1;
        padding: 4px 0;
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        letter-spacing: 0.08em;
        background: transparent;
        border: none;
        color: #4a5568;
        cursor: pointer;
        transition: color 0.1s, background 0.1s;
        border-bottom: 2px solid transparent;
    }

    .tab-btn:hover { color: #8a9bb0; }

    .tab-btn.active {
        color: #00e5cc;
        border-bottom-color: #00e5cc;
        background: rgba(0, 229, 204, 0.04);
    }

    /* Bookmark tab */
    .bm-tab-content {
        flex: 1;
        display: flex;
        flex-direction: column;
        overflow: hidden;
        min-height: 0;
    }

    .panel-header {
        display: flex;
        align-items: center;
        flex-wrap: wrap;
        gap: 4px;
        padding: 5px 8px 4px;
        border-bottom: 1px solid #1e2530;
        flex-shrink: 0;
    }

    .panel-title {
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        letter-spacing: 0.1em;
        color: #8a9bb0;
        flex: 1;
    }

    .loading-dot {
        color: #4a5568;
    }

    .count {
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        color: #00e5cc;
        background: rgba(0, 229, 204, 0.08);
        border: 1px solid rgba(0, 229, 204, 0.2);
        padding: 0 4px;
        min-width: 16px;
        text-align: center;
    }

    .export-row {
        display: flex;
        gap: 3px;
        width: 100%;
    }

    .list {
        flex: 1;
        overflow-y: auto;
        padding: 4px 0;
    }

    .list::-webkit-scrollbar { width: 3px; }
    .list::-webkit-scrollbar-track { background: transparent; }
    .list::-webkit-scrollbar-thumb { background: #1e2530; }

    .empty {
        display: flex;
        flex-direction: column;
        align-items: center;
        justify-content: center;
        gap: 4px;
        padding: 20px 8px;
        text-align: center;
    }

    .empty-icon  { font-size: 20px; color: #1e2530; }
    .empty-text  { font-family: 'JetBrains Mono', monospace; font-size: 9px; color: #8a9bb0; }
    .empty-hint  { font-size: 9px; color: #4a5568; line-height: 1.4; }

    .bookmark-item {
        display: flex;
        align-items: flex-start;
        justify-content: space-between;
        padding: 4px 8px;
        gap: 4px;
        border-bottom: 1px solid rgba(30, 37, 48, 0.5);
        transition: background 0.1s;
    }

    .bookmark-item:hover { background: rgba(0, 229, 204, 0.04); }

    .bm-info {
        display: flex;
        flex-direction: column;
        gap: 1px;
        min-width: 0;
        flex: 1;
    }

    .bm-freq {
        font-family: 'JetBrains Mono', monospace;
        font-size: 10px;
        color: #00e5cc;
        white-space: nowrap;
        overflow: hidden;
        text-overflow: ellipsis;
    }

    .bm-label {
        font-size: 9px;
        color: #8a9bb0;
        white-space: nowrap;
        overflow: hidden;
        text-overflow: ellipsis;
    }

    .bm-note {
        font-size: 8px;
        color: #4a5568;
        line-height: 1.3;
        cursor: pointer;
        transition: color 0.1s;
        word-break: break-word;
    }

    .bm-note:hover { color: #8a9bb0; }

    .bm-add-note {
        font-size: 8px;
        color: #2a3040;
        cursor: pointer;
        transition: color 0.1s;
    }

    .bm-add-note:hover { color: #4a5568; }

    .note-editor {
        width: 100%;
        font-family: 'JetBrains Mono', monospace;
        font-size: 8px;
        background: #0d1016;
        border: 1px solid #2a3040;
        color: #e8edf5;
        padding: 3px 4px;
        resize: none;
        outline: none;
        line-height: 1.4;
    }

    .note-editor:focus { border-color: #00e5cc; }

    .bm-actions {
        display: flex;
        gap: 2px;
        flex-shrink: 0;
    }

    .bm-btn {
        width: 18px;
        height: 18px;
        padding: 0;
        font-size: 9px;
        display: flex;
        align-items: center;
        justify-content: center;
        background: transparent;
        border: 1px solid #1e2530;
        color: #8a9bb0;
        cursor: pointer;
        transition: color 0.1s, border-color 0.1s;
        line-height: 1;
    }

    .bm-btn.recall:hover { color: #00e5cc; border-color: #00e5cc; }
    .bm-btn.del:hover    { color: #ff4040; border-color: #ff4040; }

    /* Signal log tab */
    .log-tab-content {
        flex: 1;
        overflow: hidden;
        min-height: 0;
        display: flex;
        flex-direction: column;
    }
</style>
