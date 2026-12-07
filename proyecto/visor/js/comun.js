// comun.js — Utilidades que usan todas las pestañas: formato, colores, tooltip,
// canvas nítidos, gráficas SVG (líneas y barras) y el registro de paneles.
"use strict";
const D = window.DATOS || null;
const $ = (id) => document.getElementById(id);
const css = (v) => getComputedStyle(document.documentElement).getPropertyValue(v).trim();
const SERIES = () => [1, 2, 3, 4, 5, 6, 7, 8].map(i => css(`--s${i}`));
const fmt = (v, d = 2) => Number(v).toLocaleString("es-MX", { minimumFractionDigits: d, maximumFractionDigits: d });
const fmtEntero = (v) => Math.round(v).toLocaleString("es-MX");
// Tiempo corto (gráficas y tablas).
const fmtTiempo = (ms) => ms >= 1000 ? `${fmt(ms / 1000, ms >= 10000 ? 1 : 2)} s` : ms >= 1 ? `${fmt(ms, ms >= 100 ? 0 : 1)} ms` : `${fmt(ms * 1000, 0)} µs`;
// Tiempo en palabras (textos para leer).
const tiempoEnPalabras = (ms) => {
  if (ms >= 60000) return `${fmt(ms / 60000, 1)} minutos`;
  if (ms >= 1000) return `${fmt(ms / 1000, ms >= 10000 ? 0 : 1)} segundos`;
  if (ms >= 1) return `${fmt(ms, ms >= 10 ? 0 : 1)} milésimas de segundo`;
  return `${fmt(ms * 1000, 0)} millonésimas de segundo`;
};
const veces = (x) => `${fmt(x, x < 10 ? 1 : 0)} veces`;
const esTactil = matchMedia("(pointer: coarse)").matches;

// ------------------------------------------------------------------ paneles (pestañas)
// Cada pestaña registra mostrar() / ocultar(). Las gráficas se dibujan al mostrarse,
// porque un elemento oculto mide 0 px de ancho.
const Visor = {
  paneles: {},
  activo: null,
  registrar(id, manejador) { this.paneles[id] = manejador; },
  redibujar() { const p = this.paneles[this.activo]; if (p && p.mostrar) p.mostrar(true); },
};

// ------------------------------------------------------------------ tooltip (mouse y dedo)
const tip = document.createElement("div");
tip.id = "tooltip";
document.body.appendChild(tip);
function mostrarTip(e, html) {
  tip.innerHTML = html; tip.style.display = "block";
  const x = Math.max(8, Math.min(e.clientX + 14, innerWidth - tip.offsetWidth - 8));
  const y = e.clientY + 14 + tip.offsetHeight > innerHeight ? e.clientY - tip.offsetHeight - 10 : e.clientY + 14;
  tip.style.left = x + "px"; tip.style.top = y + "px";
}
function ocultarTip() { tip.style.display = "none"; }
addEventListener("scroll", ocultarTip, { passive: true });
document.addEventListener("pointerdown", (e) => { if (!e.target.closest(".con-tip")) ocultarTip(); });
// Conecta un elemento a un tooltip: con mouse al pasar, con el dedo al tocar.
function conTip(elemento, html) {
  elemento.classList.add("con-tip");
  const f = (e) => mostrarTip(e, typeof html === "function" ? html(e) : html);
  elemento.addEventListener("pointermove", (e) => { if (e.pointerType === "mouse") f(e); });
  elemento.addEventListener("pointerdown", f);
  elemento.addEventListener("pointerleave", (e) => { if (e.pointerType === "mouse") ocultarTip(); });
}

// ------------------------------------------------------------------ canvas nítido en pantallas HiDPI
function prepararCanvas(cv, altoCss) {
  const dpr = window.devicePixelRatio || 1;
  const ancho = cv.clientWidth;
  if (altoCss) cv.style.height = altoCss + "px";
  const alto = altoCss ?? cv.clientHeight;
  const w = Math.round(ancho * dpr), h = Math.round(alto * dpr);
  if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
  const ctx = cv.getContext("2d");
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, ancho, alto);
  return { ctx, ancho, alto };
}

// Color de cada hilo: 8 tonos; los hilos 8–15 repiten tono con rayas.
function colorHilo(t) { return SERIES()[t % 8]; }
function rellenarHilo(ctx, t, x, y, w, h, alfa = 1) {
  ctx.globalAlpha = alfa; ctx.fillStyle = colorHilo(t); ctx.fillRect(x, y, w, h);
  if (t % 16 >= 8) {
    ctx.save(); ctx.beginPath(); ctx.rect(x, y, w, h); ctx.clip();
    ctx.strokeStyle = "rgba(255,255,255,.75)"; ctx.lineWidth = 1.5;
    for (let d = -h; d < w; d += 5) { ctx.beginPath(); ctx.moveTo(x + d, y + h); ctx.lineTo(x + d + h, y); ctx.stroke(); }
    ctx.restore();
  }
  ctx.globalAlpha = 1;
}
function leyendaHilos(cont, cuantos, nombre = "hilo") {
  cont.innerHTML = Array.from({ length: cuantos }, (_, h) =>
    `<span><i style="background:${colorHilo(h)};${h % 16 >= 8 ? "background-image:repeating-linear-gradient(135deg,rgba(255,255,255,.75) 0 1.5px,transparent 1.5px 5px)" : ""}"></i>${nombre} ${h + 1}</span>`).join("");
}

// Matriz resultado partida en bloques. eventos: [fila, col, hilo, inicio_ms, fin_ms].
// En el instante t: bloque terminado = color lleno; en proceso = se va llenando.
function dibujarBloques(cv, lado, eventos, t, enProceso) {
  const { ctx, ancho } = prepararCanvas(cv);
  const celda = ancho / lado, hueco = lado > 24 ? 1 : 2, vacio = css("--vacio");
  ctx.fillStyle = vacio;
  for (let f = 0; f < lado; f++) for (let c = 0; c < lado; c++) ctx.fillRect(c * celda + hueco / 2, f * celda + hueco / 2, celda - hueco, celda - hueco);
  let hechos = 0;
  for (const [fb, cb, h, ini, fin] of eventos) {
    const x = cb * celda + hueco / 2, y = fb * celda + hueco / 2, w = celda - hueco;
    if (t >= fin) { rellenarHilo(ctx, h, x, y, w, w); hechos++; }
    else if (t >= ini) { const p = (t - ini) / (fin - ini); rellenarHilo(ctx, h, x, y + w * (1 - p), w, w * p, 0.85); }
  }
  // Bloques asignados que todavía no terminan (sólo en vivo): contorno del color del hilo.
  if (enProceso) for (const [fb, cb, h] of enProceso) {
    ctx.strokeStyle = colorHilo(h); ctx.lineWidth = 2;
    ctx.strokeRect(cb * celda + hueco / 2 + 1, fb * celda + hueco / 2 + 1, celda - hueco - 2, celda - hueco - 2);
  }
  return hechos;
}

// Línea de tiempo: una fila por hilo, una barra por bloque calculado.
function dibujarGantt(cv, eventos, filas, tMax, t, nombre = "hilo") {
  const altoFila = Math.max(9, Math.min(18, 240 / filas)), margenInf = 22;
  const { ctx, ancho } = prepararCanvas(cv, filas * altoFila + margenInf + 4);
  ctx.font = "11px system-ui"; ctx.fillStyle = css("--texto-2"); ctx.textBaseline = "middle";
  const margenIzq = Math.ceil(ctx.measureText(`${nombre} ${filas}`).width) + 12;
  const util = ancho - margenIzq - 8, xDe = (ms) => margenIzq + (ms / tMax) * util;
  for (let h = 0; h < filas; h++) ctx.fillText(`${nombre} ${h + 1}`, 4, h * altoFila + altoFila / 2);
  ctx.strokeStyle = css("--rejilla"); ctx.lineWidth = 1;
  const paso = niceStep(tMax / 5);
  for (let ms = 0; ms <= tMax + 1e-9; ms += paso) {
    const x = xDe(ms); ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, filas * altoFila); ctx.stroke();
    ctx.fillStyle = css("--texto-2"); ctx.fillText(fmtTiempo(ms), Math.min(x - 10, ancho - 50), filas * altoFila + 12);
  }
  for (const [, , h, ini, fin] of eventos) {
    if (ini > t) continue;
    const x0 = xDe(ini), x1 = xDe(Math.min(fin, t));
    rellenarHilo(ctx, h, x0, h * altoFila + 2, Math.max(1, x1 - x0 - 1), altoFila - 4);
  }
  if (isFinite(t) && t < tMax) {
    ctx.strokeStyle = css("--texto"); ctx.beginPath(); ctx.moveTo(xDe(t), 0); ctx.lineTo(xDe(t), filas * altoFila); ctx.stroke();
  }
}

// ------------------------------------------------------------------ gráficas SVG
const NS = "http://www.w3.org/2000/svg";
function el(nombre, attrs = {}, padre) {
  const e = document.createElementNS(NS, nombre);
  for (const k in attrs) e.setAttribute(k, attrs[k]);
  if (padre) padre.appendChild(e);
  return e;
}
function escala(dom, rango, log) {
  const [d0, d1] = log ? dom.map(Math.log10) : dom;
  return (v) => rango[0] + ((log ? Math.log10(v) : v) - d0) / (d1 - d0 || 1) * (rango[1] - rango[0]);
}
function ticksLog(min, max) { const t = []; for (let e = Math.floor(Math.log10(min)); e <= Math.ceil(Math.log10(max)); e++) t.push(10 ** e); return t; }
function ticksLin(min, max, n = 5) { const paso = niceStep((max - min) / n); const t = []; for (let v = Math.ceil(min / paso) * paso; v <= max + 1e-9; v += paso) t.push(+v.toFixed(10)); return t; }
function niceStep(x) { if (!(x > 0)) return 1; const e = 10 ** Math.floor(Math.log10(x)); const f = x / e; return (f < 1.5 ? 1 : f < 3 ? 2 : f < 7 ? 5 : 10) * e; }
const etiquetaLog = (v) => v >= 1000 ? `${v / 1000} s` : v >= 1 ? `${v} ms` : `${+(v * 1000).toFixed(3)} µs`;
// Ancho del viewBox según el espacio real: así el texto no se encoge en el celular.
const anchoSvg = (cont, base = 560) => Math.max(320, Math.min(base, cont.clientWidth || base));

// Líneas con cruz y tooltip. series: [{nombre, color, puntos:[[x,y]], guion, marcas}]
function lineas(cont, { series, xs, xLog = false, yMax, yMin = 0, yEtiqueta, xEtiqueta, fmtY = (v) => fmt(v, 1),
                        fmtX = (v) => v, alto = 250, ticksX, xMin, xMax }) {
  const W = anchoSvg(cont), H = alto, m = { i: 46, d: 14, a: 12, b: 36 };
  const svg = el("svg", { viewBox: `0 0 ${W} ${H}`, role: "img" });
  cont.innerHTML = ""; cont.appendChild(svg);
  const x0 = xMin ?? Math.min(...xs), x1 = xMax ?? Math.max(...xs);
  const X = escala([x0, x1], [m.i, W - m.d], xLog), Y = escala([yMin, yMax], [H - m.b, m.a], false);
  for (const v of ticksLin(yMin, yMax)) {
    el("line", { x1: m.i, x2: W - m.d, y1: Y(v), y2: Y(v), stroke: css("--rejilla") }, svg);
    el("text", { x: m.i - 6, y: Y(v) + 4, "text-anchor": "end" }, svg).textContent = fmtY(v);
  }
  const tx = ticksX || xs;
  const cada = Math.ceil(tx.length / Math.max(2, Math.floor((W - m.i) / 46)));
  tx.forEach((v, i) => { if (i % cada === 0 || i === tx.length - 1) el("text", { x: X(v), y: H - m.b + 16, "text-anchor": "middle" }, svg).textContent = fmtX(v); });
  if (xEtiqueta) el("text", { x: (m.i + W - m.d) / 2, y: H - 3, "text-anchor": "middle" }, svg).textContent = xEtiqueta;
  if (yEtiqueta) el("text", { x: 4, y: 8 }, svg).textContent = yEtiqueta;
  for (const s of series) {
    if (!s.puntos.length) continue;
    const d = s.puntos.map(([x, y], i) => `${i ? "L" : "M"}${X(x).toFixed(1)},${Y(y).toFixed(1)}`).join("");
    el("path", { d, fill: "none", stroke: s.color, "stroke-width": 2, "stroke-dasharray": s.guion ? "5 4" : "none", "stroke-linejoin": "round" }, svg);
    if (s.marcas !== false) for (const [x, y] of s.puntos) el("circle", { cx: X(x), cy: Y(y), r: 4, fill: s.color, stroke: css("--superficie"), "stroke-width": 2 }, svg);
  }
  // Etiquetas directas al final de cada serie (si son pocas), separadas para que no se encimen.
  if (series.length <= 4 && series.length >= 2) {
    const marcas = series.filter(s => s.puntos.length).map(s => { const [x, y] = s.puntos[s.puntos.length - 1]; return { s, x: X(x), y: Y(y) - 8 }; })
      .sort((a, b) => a.y - b.y);
    for (let i = 1; i < marcas.length; i++) if (marcas[i].y - marcas[i - 1].y < 13) marcas[i].y = marcas[i - 1].y + 13;
    for (const mk of marcas) el("text", { x: mk.x - 4, y: mk.y, "text-anchor": "end", style: `fill:${css("--texto")}` }, svg).textContent = mk.s.nombre;
  }
  if (series.length >= 2) {
    const ley = document.createElement("div"); ley.className = "leyenda";
    ley.innerHTML = series.map(s => `<span><i style="background:${s.guion ? "transparent;border:1.5px dashed " + s.color : s.color}"></i>${s.nombre}</span>`).join("");
    cont.appendChild(ley);
  }
  const cruz = el("line", { y1: m.a, y2: H - m.b, stroke: css("--texto-2"), "stroke-dasharray": "3 3", visibility: "hidden" }, svg);
  const zona = el("rect", { x: m.i, y: m.a, width: W - m.i - m.d, height: H - m.a - m.b, fill: "transparent" }, svg);
  const todasX = [...new Set(series.flatMap(s => s.puntos.map(p => p[0])))];
  conTip(zona, (e) => {
    if (!todasX.length) return "Todavía no hay datos";
    const r = svg.getBoundingClientRect(), px = (e.clientX - r.left) * W / r.width;
    let mejor = todasX[0];
    for (const x of todasX) if (Math.abs(X(x) - px) < Math.abs(X(mejor) - px)) mejor = x;
    cruz.setAttribute("x1", X(mejor)); cruz.setAttribute("x2", X(mejor)); cruz.setAttribute("visibility", "visible");
    const filas = series.map(s => { const p = s.puntos.find(q => q[0] === mejor); return p ? `<div><i style="display:inline-block;width:9px;height:9px;border-radius:2px;background:${s.color};margin-right:5px"></i>${s.nombre}: <b>${fmtY(p[1])}</b></div>` : ""; }).join("");
    return `<div style="margin-bottom:3px">${xEtiqueta || ""} ${fmtX(mejor)}</div>${filas}`;
  });
  zona.addEventListener("pointerleave", () => cruz.setAttribute("visibility", "hidden"));
  return { svg, X, Y };
}

// Barras agrupadas en escala logarítmica. series: [{nombre, color, valores, rayado}]
function barras(cont, { categorias, series, fmtV = fmtTiempo, etiquetas, alto = 270, catEtiqueta = (c) => c, base = 560 }) {
  const W = anchoSvg(cont, base), H = alto, m = { i: 52, d: 10, a: 24, b: 30 };
  const svg = el("svg", { viewBox: `0 0 ${W} ${H}`, role: "img" });
  cont.innerHTML = ""; cont.appendChild(svg);
  const todos = series.flatMap(s => s.valores);
  const lo = 10 ** Math.floor(Math.log10(Math.min(...todos))), hi = 10 ** Math.ceil(Math.log10(Math.max(...todos)));
  const Y = escala([lo, hi], [H - m.b, m.a], true);
  for (const v of ticksLog(lo, hi)) {
    el("line", { x1: m.i, x2: W - m.d, y1: Y(v), y2: Y(v), stroke: css("--rejilla") }, svg);
    el("text", { x: m.i - 6, y: Y(v) + 4, "text-anchor": "end" }, svg).textContent = etiquetaLog(v);
  }
  const grupo = (W - m.i - m.d) / categorias.length, anchoB = Math.min(46, (grupo * 0.72) / series.length);
  const defs = el("defs", {}, svg);
  series.forEach((s, k) => {
    if (!s.rayado) return;
    const p = el("pattern", { id: `ray${k}${cont.id}`, width: 6, height: 6, patternUnits: "userSpaceOnUse", patternTransform: "rotate(45)" }, defs);
    el("rect", { width: 6, height: 6, fill: s.color }, p);
    el("line", { x1: 0, y1: 0, x2: 0, y2: 6, stroke: "rgba(255,255,255,.7)", "stroke-width": 2 }, p);
  });
  categorias.forEach((c, i) => {
    const x0 = m.i + i * grupo + (grupo - anchoB * series.length - 2 * (series.length - 1)) / 2;
    series.forEach((s, k) => {
      const v = s.valores[i], x = x0 + k * (anchoB + 2), y = Y(v);
      const b = el("rect", { x, y, width: anchoB, height: Math.max(1, H - m.b - y), rx: 3, fill: s.rayado ? `url(#ray${k}${cont.id})` : s.color }, svg);
      conTip(b, `${catEtiqueta(c)} · ${s.nombre}: <b>${fmtV(v)}</b>${s.rayado ? " (estimado)" : ""}`);
    });
    el("text", { x: m.i + i * grupo + grupo / 2, y: H - m.b + 16, "text-anchor": "middle" }, svg).textContent = catEtiqueta(c);
    if (etiquetas) el("text", { x: m.i + i * grupo + grupo / 2, y: m.a - 9, "text-anchor": "middle", style: `fill:${css("--texto")};font-weight:600` }, svg).textContent = etiquetas[i];
  });
  const ley = document.createElement("div"); ley.className = "leyenda";
  ley.innerHTML = series.map(s => `<span><i style="background:${s.color}${s.rayado ? ";background-image:repeating-linear-gradient(135deg,rgba(255,255,255,.7) 0 2px,transparent 2px 6px)" : ""}"></i>${s.nombre}</span>`).join("");
  cont.appendChild(ley);
}

function tabla(cont, encabezados, filas) {
  cont.innerHTML = `<div class="tabla-scroll"><table><tr>${encabezados.map(h => `<th>${h}</th>`).join("")}</tr>${filas.map(f => `<tr>${f.map(c => `<td>${c}</td>`).join("")}</tr>`).join("")}</table></div>`;
}
