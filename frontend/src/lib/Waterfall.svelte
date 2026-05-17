<script>
    import { onMount, onDestroy } from 'svelte';
    import { get } from 'svelte/store';
    import { fftFrame, dbfsMin, dbfsMax, tuningStep, waterfallSpeed, tune } from '../stores/sdr.js';
    import { FFT_SIZE, binToFreq } from '../utils/frameParser.js';
    import { waterfallRow } from '../stores/signals.js';
    import WaterfallTrails from './WaterfallTrails.svelte';

    export let height = 400;

    const WATERFALL_ROWS = 512;

    let canvas;
    let gl = null;
    let program, texture, vertexBuffer;
    let currentRow   = 0;
    let frameCount   = 0;
    let loc          = {};
    let rafId        = null;
    const floatRow   = new Float32Array(FFT_SIZE);

    // Last received frame (for click-to-tune frequency mapping)
    let lastFrame = null;

    let unsubFft, unsubMin, unsubMax;

    // ── GLSL ────────────────────────────────────────────────────────
    const VS = `
        attribute vec2 a_pos;
        varying   vec2 v_uv;
        void main() {
            gl_Position = vec4(a_pos, 0.0, 1.0);
            v_uv = vec2(a_pos.x * 0.5 + 0.5, 0.5 - a_pos.y * 0.5);
        }`;

    const FS = `
        precision mediump float;
        uniform sampler2D u_tex;
        uniform float     u_rowOffset;
        uniform float     u_dbfsMin;
        uniform float     u_dbfsMax;
        varying vec2      v_uv;

        vec3 sdrColormap(float t) {
            t = clamp(t, 0.0, 1.0);
            if (t < 0.2)  return mix(vec3(0.0, 0.0, 0.0),   vec3(0.0, 0.0, 1.0),   t / 0.2);
            if (t < 0.4)  return mix(vec3(0.0, 0.0, 1.0),   vec3(0.0, 1.0, 1.0),   (t - 0.2) / 0.2);
            if (t < 0.6)  return mix(vec3(0.0, 1.0, 1.0),   vec3(0.0, 1.0, 0.0),   (t - 0.4) / 0.2);
            if (t < 0.75) return mix(vec3(0.0, 1.0, 0.0),   vec3(1.0, 1.0, 0.0),   (t - 0.6)  / 0.15);
            if (t < 0.9)  return mix(vec3(1.0, 1.0, 0.0),   vec3(1.0, 0.0, 0.0),   (t - 0.75) / 0.15);
                          return mix(vec3(1.0, 0.0, 0.0),   vec3(1.0, 1.0, 1.0),   (t - 0.9)  / 0.1);
        }

        void main() {
            float ty   = fract(u_rowOffset - v_uv.y);
            float dbfs = texture2D(u_tex, vec2(v_uv.x, ty)).r;
            float t    = clamp((dbfs - u_dbfsMin) / (u_dbfsMax - u_dbfsMin), 0.0, 1.0);
            gl_FragColor = vec4(sdrColormap(t), 1.0);
        }`;

    // ── GL init ──────────────────────────────────────────────────────
    function makeShader(type, src) {
        const sh = gl.createShader(type);
        gl.shaderSource(sh, src);
        gl.compileShader(sh);
        if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS))
            throw new Error('Shader: ' + gl.getShaderInfoLog(sh));
        return sh;
    }

    function initGL() {
        gl = canvas.getContext('webgl');
        if (!gl) { console.error('WebGL not supported'); return; }

        const ext = gl.getExtension('OES_texture_float');
        if (!ext) { console.error('OES_texture_float not supported'); return; }

        const vs = makeShader(gl.VERTEX_SHADER,   VS);
        const fs = makeShader(gl.FRAGMENT_SHADER, FS);
        program  = gl.createProgram();
        gl.attachShader(program, vs); gl.deleteShader(vs);
        gl.attachShader(program, fs); gl.deleteShader(fs);
        gl.linkProgram(program);
        if (!gl.getProgramParameter(program, gl.LINK_STATUS))
            throw new Error('Link: ' + gl.getProgramInfoLog(program));

        loc = {
            pos:       gl.getAttribLocation(program,  'a_pos'),
            tex:       gl.getUniformLocation(program, 'u_tex'),
            rowOffset: gl.getUniformLocation(program, 'u_rowOffset'),
            dbfsMin:   gl.getUniformLocation(program, 'u_dbfsMin'),
            dbfsMax:   gl.getUniformLocation(program, 'u_dbfsMax'),
        };

        vertexBuffer = gl.createBuffer();
        gl.bindBuffer(gl.ARRAY_BUFFER, vertexBuffer);
        gl.bufferData(gl.ARRAY_BUFFER,
            new Float32Array([-1,-1, 1,-1, -1,1, 1,1]),
            gl.STATIC_DRAW);

        texture = gl.createTexture();
        gl.bindTexture(gl.TEXTURE_2D, texture);
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.LUMINANCE,
                      FFT_SIZE, WATERFALL_ROWS, 0,
                      gl.LUMINANCE, gl.FLOAT, null);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.REPEAT);

        draw();
    }

    // ── Per-frame upload (respects waterfallSpeed) ───────────────────
    function uploadFrame(frame) {
        if (!gl || !texture) return;

        frameCount++;
        // Skip every N-1 out of N frames when speed > 1
        if (frameCount % get(waterfallSpeed) !== 0) return;

        const { bins } = frame;
        const n = Math.min(bins.length, FFT_SIZE);
        for (let i = 0; i < n; i++) floatRow[i] = bins[i];

        gl.bindTexture(gl.TEXTURE_2D, texture);
        gl.texSubImage2D(gl.TEXTURE_2D, 0,
                         0, currentRow, FFT_SIZE, 1,
                         gl.LUMINANCE, gl.FLOAT, floatRow);
        // Publish current row index before incrementing so signal trails can map it
        waterfallRow.set(currentRow);
        currentRow = (currentRow + 1) % WATERFALL_ROWS;

        scheduleRender();
    }

    function scheduleRender() {
        if (!rafId) rafId = requestAnimationFrame(draw);
    }

    function draw() {
        rafId = null;
        if (!gl || !program) return;

        gl.viewport(0, 0, canvas.width, canvas.height);
        gl.useProgram(program);

        gl.bindBuffer(gl.ARRAY_BUFFER, vertexBuffer);
        gl.enableVertexAttribArray(loc.pos);
        gl.vertexAttribPointer(loc.pos, 2, gl.FLOAT, false, 0, 0);

        gl.activeTexture(gl.TEXTURE0);
        gl.bindTexture(gl.TEXTURE_2D, texture);
        gl.uniform1i(loc.tex, 0);

        const newestRow = (currentRow - 1 + WATERFALL_ROWS) % WATERFALL_ROWS;
        gl.uniform1f(loc.rowOffset, newestRow / WATERFALL_ROWS);
        gl.uniform1f(loc.dbfsMin,   get(dbfsMin));
        gl.uniform1f(loc.dbfsMax,   get(dbfsMax));

        gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
    }

    // ── Lifecycle ────────────────────────────────────────────────────
    onMount(() => {
        canvas.width  = canvas.offsetWidth  || FFT_SIZE;
        canvas.height = height;
        initGL();

        unsubFft = fftFrame.subscribe(f => {
            if (f) { lastFrame = f; uploadFrame(f); }
        });
        unsubMin = dbfsMin.subscribe(() => scheduleRender());
        unsubMax = dbfsMax.subscribe(() => scheduleRender());
    });

    onDestroy(() => {
        if (unsubFft) unsubFft();
        if (unsubMin) unsubMin();
        if (unsubMax) unsubMax();
        if (rafId) cancelAnimationFrame(rafId);
        if (gl) {
            gl.deleteTexture(texture);
            gl.deleteBuffer(vertexBuffer);
            gl.deleteProgram(program);
        }
    });

    // ── Click-to-tune ─────────────────────────────────────────────────
    // The waterfall has no left/right padding — maps full canvas width to full bandwidth.
    function xToFreq(cssX) {
        if (!lastFrame) return null;
        const { centerFreq, sampleRate } = lastFrame;
        const frac = cssX / canvas.offsetWidth;
        return centerFreq - sampleRate / 2 + frac * sampleRate;
    }

    function onClick(e) {
        if (!lastFrame) return;
        const rect = canvas.getBoundingClientRect();
        const x    = e.clientX - rect.left;
        const freq = xToFreq(x);
        if (freq !== null) tune(freq);
    }

    function onWheel(e) {
        e.preventDefault();
        if (!lastFrame) return;
        const dir     = e.deltaY > 0 ? -1 : 1;
        const newFreq = lastFrame.centerFreq + dir * get(tuningStep);
        tune(newFreq);
    }
</script>

<div class="waterfall-wrap" style="height:{height}px">
    <canvas
        bind:this={canvas}
        on:click={onClick}
        on:wheel|passive={false}
        on:wheel={onWheel}
    ></canvas>
    <WaterfallTrails />
</div>

<style>
    .waterfall-wrap {
        position: relative;
        width: 100%;
        background: #0a0c0f;
        overflow: hidden;
        cursor: crosshair;
    }

    /* Subtle scanline overlay */
    .waterfall-wrap::after {
        content: '';
        position: absolute;
        inset: 0;
        background: repeating-linear-gradient(
            to bottom,
            transparent 0px,
            transparent 2px,
            rgba(0, 0, 0, 0.06) 2px,
            rgba(0, 0, 0, 0.06) 3px
        );
        pointer-events: none;
    }

    canvas {
        display: block;
        width: 100%;
        height: 100%;
    }
</style>
