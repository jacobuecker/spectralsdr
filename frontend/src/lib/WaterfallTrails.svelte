<script>
    import { onMount, onDestroy } from 'svelte';
    import { activeSignals, waterfallRow } from '../stores/signals.js';
    import { modulationColor, hexToRgba } from '../utils/modulation.js';

    const WATERFALL_ROWS = 512;

    let canvas;
    let ctx;
    let rafId = null;

    let unsubSignals, unsubRow;

    function scheduleRender() {
        if (!rafId) rafId = requestAnimationFrame(render);
    }

    function render() {
        rafId = null;
        if (!ctx || !canvas) return;

        const W = canvas.offsetWidth;
        const H = canvas.offsetHeight;
        canvas.width  = W;
        canvas.height = H;

        ctx.clearRect(0, 0, W, H);

        const currentRow  = $waterfallRow;
        const newestRow   = (currentRow - 1 + WATERFALL_ROWS) % WATERFALL_ROWS;
        const rowHeight   = H / WATERFALL_ROWS;

        for (const sig of $activeSignals.values()) {
            const baseColor = sig.modulation
                ? modulationColor(sig.modulation)
                : '#ffffff';

            const trailLen = sig.trail.length;
            for (let i = 0; i < trailLen; i++) {
                const entry = sig.trail[i];
                // age: 0 = newest, 1 = oldest
                const age   = (trailLen - 1 - i) / Math.max(1, trailLen - 1);
                const alpha = sig.modulation
                    ? 0.40 - age * 0.35
                    : 0.20 - age * 0.15;
                if (alpha <= 0.01) continue;

                ctx.fillStyle = hexToRgba(baseColor, alpha);

                const rowsAgo = (newestRow - entry.row + WATERFALL_ROWS) % WATERFALL_ROWS;
                const y       = rowsAgo * rowHeight;

                const leftPx  = Math.max(0, (entry.leftPct  / 100) * W);
                const rightPx = Math.min(W, (entry.rightPct / 100) * W);
                const wPx     = Math.max(1, rightPx - leftPx);

                ctx.fillRect(leftPx, y, wPx, rowHeight + 1);
            }
        }
    }

    onMount(() => {
        ctx = canvas.getContext('2d');
        unsubSignals = activeSignals.subscribe(() => scheduleRender());
        unsubRow     = waterfallRow.subscribe(() => scheduleRender());
    });

    onDestroy(() => {
        if (unsubSignals) unsubSignals();
        if (unsubRow)     unsubRow();
        if (rafId)        cancelAnimationFrame(rafId);
    });
</script>

<canvas bind:this={canvas} class="trails-canvas"></canvas>

<style>
    .trails-canvas {
        position: absolute;
        inset: 0;
        width: 100%;
        height: 100%;
        pointer-events: none;
    }
</style>
