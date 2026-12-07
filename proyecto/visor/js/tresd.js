// tresd.js — Pestaña 7: una dona 3D que se gira con el dedo. En cada cuadro se hace
// UNA multiplicación V(N×4) · R(4×4) en este dispositivo y se mide cuánto tarda.
"use strict";
(function tresd() {
  const cv = $("cv-toro");
  const MALLAS = { 640: [40, 16], 4000: [100, 40], 30000: [250, 120], 120000: [500, 240] };
  let U, Vv, N, V, P, aristas = null;
  let giroY = 0.6, giroX = 0.5, arrastre = null, pausa = false, activo = false;
  const tiempos = [];
  let ultimoCuadro = 0, fps = 0, ultimosNumeros = 0;

  // Vértices (x, y, z, 1) de una dona: una fila de V por vértice.
  function construir(n) {
    [U, Vv] = MALLAS[n]; N = U * Vv;
    V = new Float32Array(N * 4); P = new Float32Array(N * 4);
    for (let iu = 0; iu < U; iu++) for (let iv = 0; iv < Vv; iv++) {
      const u = 2 * Math.PI * iu / U, w = 2 * Math.PI * iv / Vv, f = (iu * Vv + iv) * 4;
      V[f] = (1 + 0.4 * Math.cos(w)) * Math.cos(u); V[f + 1] = 0.4 * Math.sin(w); V[f + 2] = (1 + 0.4 * Math.cos(w)) * Math.sin(u); V[f + 3] = 1;
    }
    aristas = null;
    if (N <= 4000) {
      aristas = new Uint32Array(N * 4);
      let k = 0;
      for (let u = 0; u < U; u++) for (let v = 0; v < Vv; v++) {
        const a = u * Vv + v;
        aristas[k++] = a; aristas[k++] = ((u + 1) % U) * Vv + v;
        aristas[k++] = a; aristas[k++] = u * Vv + (v + 1) % Vv;
      }
    }
    tiempos.length = 0;
  }
  // R = (Rx · Ry)ᵀ, porque los vértices son filas: P = V · R.
  function rotacion() {
    const ca = Math.cos(giroY), sa = Math.sin(giroY), cb = Math.cos(giroX), sb = Math.sin(giroX);
    const m = [[ca, 0, sa], [sb * sa, cb, -sb * ca], [-cb * sa, sb, cb * ca]];
    const R = new Float32Array(16);
    for (let f = 0; f < 3; f++) for (let c = 0; c < 3; c++) R[c * 4 + f] = m[f][c];
    R[15] = 1;
    return R;
  }
  // La multiplicación de matrices: (N×4) · (4×4).
  function multiplicar(V, R, P, n) {
    for (let i = 0; i < n; i++) {
      const f = i * 4, v0 = V[f], v1 = V[f + 1], v2 = V[f + 2], v3 = V[f + 3];
      for (let j = 0; j < 4; j++) P[f + j] = v0 * R[j] + v1 * R[4 + j] + v2 * R[8 + j] + v3 * R[12 + j];
    }
  }

  function cuadro(ahora) {
    if (!activo) return;
    if (!pausa && !arrastre) giroY += 0.012;
    const R = rotacion();
    const t0 = performance.now();
    multiplicar(V, R, P, N);
    tiempos.push(performance.now() - t0);
    if (tiempos.length > 40) tiempos.shift();
    if (ultimoCuadro) fps = 0.9 * fps + 0.1 * (1000 / Math.max(1, ahora - ultimoCuadro));
    ultimoCuadro = ahora;
    dibujar();
    if (ahora - ultimosNumeros > 300) { ultimosNumeros = ahora; numeros(); }
    requestAnimationFrame(cuadro);
  }

  function dibujar() {
    const { ctx, ancho, alto } = prepararCanvas(cv);
    const f = Math.min(ancho, alto) * 0.95, cx = ancho / 2, cy = alto / 2, zMin = 2.0, zMax = 4.8;
    const color = css("--acento");
    if (aristas) {
      const xs = new Float32Array(N), ys = new Float32Array(N), zs = new Float32Array(N);
      for (let i = 0; i < N; i++) { const z = P[i * 4 + 2] + 3.4; xs[i] = cx + f * P[i * 4] / z; ys[i] = cy - f * P[i * 4 + 1] / z; zs[i] = z; }
      const orden = Array.from({ length: aristas.length / 2 }, (_, k) => k);
      orden.sort((p, q) => (zs[aristas[2 * q]] + zs[aristas[2 * q + 1]]) - (zs[aristas[2 * p]] + zs[aristas[2 * p + 1]]));
      ctx.lineWidth = N > 1000 ? 0.8 : 1.2; ctx.strokeStyle = color;
      for (const k of orden) {
        const a = aristas[2 * k], b = aristas[2 * k + 1], z = (zs[a] + zs[b]) / 2;
        ctx.globalAlpha = 0.12 + 0.88 * (1 - (z - zMin) / (zMax - zMin));
        ctx.beginPath(); ctx.moveTo(xs[a], ys[a]); ctx.lineTo(xs[b], ys[b]); ctx.stroke();
      }
      ctx.globalAlpha = 1;
    } else {
      // Muchos puntos: se pintan directo en los píxeles (más rápido que dibujar uno por uno).
      const dpr = window.devicePixelRatio || 1, W = cv.width, H = cv.height;
      const img = ctx.createImageData(W, H), d = img.data;
      const [r, g, b] = [16, 8, 0].map(s => (parseInt(color.slice(1), 16) >> s) & 255);
      for (let i = 0; i < N; i++) {
        const z = P[i * 4 + 2] + 3.4;
        const x = Math.round((cx + f * P[i * 4] / z) * dpr), y = Math.round((cy - f * P[i * 4 + 1] / z) * dpr);
        if (x < 0 || y < 0 || x >= W || y >= H) continue;
        const o = (y * W + x) * 4, a = Math.round(255 * (0.15 + 0.85 * (1 - (z - zMin) / (zMax - zMin))));
        if (d[o + 3] < a) { d[o] = r; d[o + 1] = g; d[o + 2] = b; d[o + 3] = a; }
      }
      ctx.putImageData(img, 0, 0);
    }
    ctx.fillStyle = css("--texto-2"); ctx.font = "12px system-ui";
    ctx.fillText(esTactil ? "arrastra con el dedo para girarla" : "arrastra con el mouse para girarla", 10, alto - 10);
  }

  function numeros() {
    const ms = tiempos.reduce((a, b) => a + b, 0) / Math.max(1, tiempos.length);
    const porSeg = ms > 0 ? N / (ms / 1000) : 0;
    $("toro-vivo").innerHTML = `
      <div class="kpi"><div class="valor">${ms < 0.1 ? fmt(ms * 1000, 0) + " µs" : fmt(ms, 2) + " ms"}</div><div class="etiqueta">tarda la multiplicación (${fmtEntero(N)}×4)·(4×4) de cada cuadro</div></div>
      <div class="kpi"><div class="valor">${fmt(porSeg / 1e6, porSeg > 1e7 ? 0 : 1)} M</div><div class="etiqueta">puntos por segundo podría mover este dispositivo (en JavaScript, 1 hilo)</div></div>`;
  }

  if (D && D.tresd && D.tresd.grande) {
    const G = D.tresd.grande;
    $("tresd-cpp").innerHTML = `<p class="nota">En la laptop, con nuestro programa en C++ y ${D.maquina.hilos} hilos:
      <b>${fmt(G.vertices_por_segundo / 1e6, 0)} millones de puntos por segundo</b> (${fmtEntero(G.vertices)} puntos × ${G.cuadros}
      cuadros en una sola multiplicación de ${tiempoEnPalabras(G.tiempo_ms)}). A 60 cuadros por segundo alcanzaría para mover
      ~${fmt(G.vertices_por_segundo / 60 / 1e6, 1)} millones de puntos en cada cuadro.</p>`;
  }

  cv.addEventListener("pointerdown", (e) => { cv.setPointerCapture(e.pointerId); arrastre = [e.clientX, e.clientY]; });
  cv.addEventListener("pointermove", (e) => {
    if (!arrastre) return;
    giroY += (e.clientX - arrastre[0]) * 0.01; giroX += (e.clientY - arrastre[1]) * 0.01;
    arrastre = [e.clientX, e.clientY];
  });
  const soltar = () => { arrastre = null; };
  cv.addEventListener("pointerup", soltar); cv.addEventListener("pointercancel", soltar);
  $("toro-n").onchange = () => construir(+$("toro-n").value);
  $("toro-pausa").onclick = () => { pausa = !pausa; $("toro-pausa").textContent = pausa ? "▶ Girar solo" : "⏸ Pausa"; };

  construir(640);
  Visor.registrar("tresd", {
    mostrar() { if (!activo) { activo = true; ultimoCuadro = 0; requestAnimationFrame(cuadro); } },
    ocultar() { activo = false; },
  });
})();
