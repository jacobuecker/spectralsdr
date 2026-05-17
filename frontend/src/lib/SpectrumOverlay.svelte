<script>
    import { onMount, onDestroy } from 'svelte';
    import { get } from 'svelte/store';
    import { fftFrame, dbfsMin, dbfsMax, tuningStep, tune } from '../stores/sdr.js';
    import { FFT_SIZE, binToFreq, formatFreq } from '../utils/frameParser.js';
    import { processFftFrame } from '../stores/signals.js';

    export let height = 180;

    /** Left margin reserved for dBFS axis labels. */
    const PAD_LEFT   = 52;
    const PAD_RIGHT  = 8;
    const PAD_TOP    = 8;
    const PAD_BOTTOM = 24;  // space for frequency labels

    let canvas;
    let ctx;
    let dpr = 1;

    // Peak-hold state
    let peakBins = null;

    // Cursor crosshair state (CSS pixels)
    let cursorX  = -1;
    let cursorY  = -1;

    // Amber tuning cursor that fades after a click-to-tune
    let tuneCursorX     = -1;
    let tuneCursorAlpha = 0;
    let tuneFadeId      = null;

    // Current frame reference (for cursor readout and click-to-tune)
    let currentFrame = null;

    let unsubFft, unsubMin, unsubMax;
    let rafId = null;

    // ── Drawing ──────────────────────────────────────────────────────
    function scheduleRender() {
        if (!rafId) rafId = requestAnimationFrame(render);
    }

    function render() {
        rafId = null;
        if (!ctx || !currentFrame) return;

        const { bins, centerFreq, sampleRate } = currentFrame;
        const W  = canvas.width  / dpr;
        const H  = canvas.height / dpr;
        const pw = W - PAD_LEFT - PAD_RIGHT;   // plot width
        const ph = H - PAD_TOP  - PAD_BOTTOM;  // plot height
        const dmin = get(dbfsMin);
        const dmax = get(dbfsMax);

        ctx.save();
        ctx.scale(dpr, dpr);

        // Background
        ctx.fillStyle = '#0a0c0f';
        ctx.fillRect(0, 0, W, H);

        // ── Grid lines ────────────────────────────────────────────
        ctx.strokeStyle = '#1e2530';
        ctx.lineWidth   = 1;

        const dbStep  = 10;
        const dbStart = Math.ceil(dmin / dbStep) * dbStep;
        for (let db = dbStart; db <= dmax; db += dbStep) {
            const y = PAD_TOP + ph * (1 - (db - dmin) / (dmax - dmin));
            ctx.beginPath();
            ctx.moveTo(PAD_LEFT, y);
            ctx.lineTo(PAD_LEFT + pw, y);
            ctx.stroke();
        }

        for (let i = 1; i < 9; i++) {
            const x = PAD_LEFT + pw * i / 9;
            ctx.beginPath();
            ctx.moveTo(x, PAD_TOP);
            ctx.lineTo(x, PAD_TOP + ph);
            ctx.stroke();
        }

        // ── Spectrum fill ─────────────────────────────────────────
        const n = Math.min(bins.length, FFT_SIZE);

        if (!peakBins || peakBins.length !== n) {
            peakBins = new Float32Array(bins);
        }

        ctx.beginPath();
        ctx.moveTo(PAD_LEFT, PAD_TOP + ph);

        for (let i = 0; i < n; i++) {
            const x = PAD_LEFT + pw * i / n;
            const t = (bins[i] - dmin) / (dmax - dmin);
            const y = PAD_TOP + ph * (1 - t);
            ctx.lineTo(x, y);
            peakBins[i] = Math.max(peakBins[i] - 0.2, bins[i]);
        }
        ctx.lineTo(PAD_LEFT + pw, PAD_TOP + ph);
        ctx.closePath();

        const grad = ctx.createLinearGradient(0, PAD_TOP, 0, PAD_TOP + ph);
        grad.addColorStop(0, 'rgba(0, 229, 204, 0.25)');
        grad.addColorStop(1, 'rgba(0, 229, 204, 0.00)');
        ctx.fillStyle = grad;
        ctx.fill();

        // Spectrum line
        ctx.beginPath();
        for (let i = 0; i < n; i++) {
            const x = PAD_LEFT + pw * i / n;
            const t = (bins[i] - dmin) / (dmax - dmin);
            const y = PAD_TOP + ph * (1 - t);
            if (i === 0) ctx.moveTo(x, y);
            else         ctx.lineTo(x, y);
        }
        ctx.strokeStyle = '#00e5cc';
        ctx.lineWidth   = 1.5;
        ctx.stroke();

        // ── Peak hold line ────────────────────────────────────────
        ctx.beginPath();
        for (let i = 0; i < n; i++) {
            const x = PAD_LEFT + pw * i / n;
            const t = (peakBins[i] - dmin) / (dmax - dmin);
            const y = PAD_TOP + ph * (1 - t);
            if (i === 0) ctx.moveTo(x, y);
            else         ctx.lineTo(x, y);
        }
        ctx.strokeStyle = 'rgba(255, 179, 0, 0.6)';
        ctx.lineWidth   = 1;
        ctx.stroke();

        // ── Frequency axis labels ─────────────────────────────────
        ctx.fillStyle    = '#8a9bb0';
        ctx.font         = '11px JetBrains Mono, monospace';
        ctx.textAlign    = 'center';
        ctx.textBaseline = 'top';
        const freqLabelY = PAD_TOP + ph + 6;
        for (let i = 0; i <= 8; i++) {
            const binIdx = Math.round(i * (n - 1) / 8);
            const freq   = binToFreq(binIdx, centerFreq, sampleRate, FFT_SIZE);
            const x      = PAD_LEFT + pw * i / 8;
            ctx.fillText(formatFreq(freq), x, freqLabelY);
        }

        // ── dBFS axis labels ──────────────────────────────────────
        ctx.textAlign    = 'right';
        ctx.textBaseline = 'middle';
        ctx.font         = '10px JetBrains Mono, monospace';
        for (let db = dbStart; db <= dmax; db += dbStep) {
            const y = PAD_TOP + ph * (1 - (db - dmin) / (dmax - dmin));
            ctx.fillText(db + ' dB', PAD_LEFT - 4, y);
        }

        // ── Amber tuning cursor (click-to-tune indicator) ─────────
        if (tuneCursorAlpha > 0 && tuneCursorX >= PAD_LEFT && tuneCursorX <= PAD_LEFT + pw) {
            ctx.strokeStyle = `rgba(255, 179, 0, ${tuneCursorAlpha})`;
            ctx.lineWidth   = 1.5;
            ctx.setLineDash([]);
            ctx.beginPath();
            ctx.moveTo(tuneCursorX, PAD_TOP);
            ctx.lineTo(tuneCursorX, PAD_TOP + ph);
            ctx.stroke();
        }

        // ── Crosshair cursor + readout tooltip ───────────────────
        if (cursorX >= PAD_LEFT && cursorX <= PAD_LEFT + pw) {
            const cx = cursorX;
            ctx.strokeStyle = 'rgba(255,255,255,0.3)';
            ctx.lineWidth   = 1;
            ctx.setLineDash([4, 4]);
            ctx.beginPath();
            ctx.moveTo(cx, PAD_TOP);
            ctx.lineTo(cx, PAD_TOP + ph);
            ctx.stroke();
            ctx.setLineDash([]);

            const binIdx = Math.round((cx - PAD_LEFT) / pw * (n - 1));
            const freq   = binToFreq(binIdx, centerFreq, sampleRate, FFT_SIZE);
            const dbVal  = bins[Math.max(0, Math.min(n - 1, binIdx))];
            const label  = `${formatFreq(freq)}  ${dbVal.toFixed(1)} dB`;

            ctx.font       = '11px JetBrains Mono, monospace';
            ctx.textAlign  = 'left';
            const tw       = ctx.measureText(label).width;
            const tooltipX = Math.min(cx + 6, PAD_LEFT + pw - tw - 10);
            const tooltipY = PAD_TOP + 8;

            ctx.fillStyle = 'rgba(10, 12, 15, 0.85)';
            ctx.fillRect(tooltipX - 4, tooltipY - 2, tw + 8, 18);
            ctx.fillStyle = '#00e5cc';
            ctx.fillText(label, tooltipX, tooltipY);
        }

        ctx.restore();
    }

    // ── Tune-cursor fade ──────────────────────────────────────────────
    // 800 ms at 60 fps ≈ 48 frames; step = 1/48 ≈ 0.021
    function startTuneCursorFade(x) {
        tuneCursorX     = x;
        tuneCursorAlpha = 1.0;
        if (tuneFadeId) cancelAnimationFrame(tuneFadeId);
        animateTuneCursor();
    }

    function animateTuneCursor() {
        tuneCursorAlpha -= 0.021;
        scheduleRender();
        if (tuneCursorAlpha > 0) {
            tuneFadeId = requestAnimationFrame(animateTuneCursor);
        } else {
            tuneCursorX = -1;
            tuneFadeId  = null;
        }
    }

    // ── Resize ────────────────────────────────────────────────────────
    function resize() {
        dpr           = window.devicePixelRatio || 1;
        canvas.width  = canvas.offsetWidth * dpr;
        canvas.height = height * dpr;
        scheduleRender();
    }

    // ── Lifecycle ─────────────────────────────────────────────────────
    onMount(() => {
        ctx = canvas.getContext('2d');
        resize();

        unsubFft = fftFrame.subscribe(f => {
            if (f) { currentFrame = f; processFftFrame(f); scheduleRender(); }
        });
        unsubMin = dbfsMin.subscribe(() => scheduleRender());
        unsubMax = dbfsMax.subscribe(() => scheduleRender());

        const ro = new ResizeObserver(resize);
        ro.observe(canvas);
        return () => ro.disconnect();
    });

    onDestroy(() => {
        if (unsubFft) unsubFft();
        if (unsubMin) unsubMin();
        if (unsubMax) unsubMax();
        if (rafId)    cancelAnimationFrame(rafId);
        if (tuneFadeId) cancelAnimationFrame(tuneFadeId);
    });

    // ── Interaction ───────────────────────────────────────────────────
    function plotWidth() {
        return canvas.offsetWidth - PAD_LEFT - PAD_RIGHT;
    }

    function xToFreq(cssX) {
        if (!currentFrame) return null;
        const pw = plotWidth();
        const { bins, centerFreq, sampleRate } = currentFrame;
        const n      = Math.min(bins.length, FFT_SIZE);
        const binIdx = Math.round((cssX - PAD_LEFT) / pw * (n - 1));
        return binToFreq(Math.max(0, Math.min(n - 1, binIdx)), centerFreq, sampleRate, FFT_SIZE);
    }

    function onMouseMove(e) {
        const rect = canvas.getBoundingClientRect();
        cursorX = e.clientX - rect.left;
        cursorY = e.clientY - rect.top;
        scheduleRender();
    }

    function onMouseLeave() {
        cursorX = cursorY = -1;
        scheduleRender();
    }

    function onClick(e) {
        if (!currentFrame) return;
        const rect = canvas.getBoundingClientRect();
        const x    = e.clientX - rect.left;
        if (x < PAD_LEFT || x > PAD_LEFT + plotWidth()) return;
        const freq = xToFreq(x);
        if (freq !== null) {
            tune(freq);
            startTuneCursorFade(x);
        }
    }

    function onWheel(e) {
        e.preventDefault();
        if (!currentFrame) return;
        const dir    = e.deltaY > 0 ? -1 : 1;
        const newFreq = currentFrame.centerFreq + dir * get(tuningStep);
        tune(newFreq);
    }
</script>

<div class="spectrum-wrap" style="height:{height}px">
    <canvas
        bind:this={canvas}
        on:mousemove={onMouseMove}
        on:mouseleave={onMouseLeave}
        on:click={onClick}
        on:wheel|passive={false}
        on:wheel={onWheel}
    ></canvas>
</div>

<style>
    .spectrum-wrap {
        width: 100%;
        background: #0a0c0f;
        border-bottom: 1px solid #1e2530;
    }

    canvas {
        display: block;
        width: 100%;
        height: 100%;
        cursor: crosshair;
    }
</style>
