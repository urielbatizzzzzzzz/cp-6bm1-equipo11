// red.js — La red entrenada en el navegador: lee pesos.js y hace las mismas
// 3 multiplicaciones de matrices que el programa en C++ para adivinar un dígito.
// Sin dependencias; también se puede cargar en Node para probarla.
"use strict";
const Red = (() => {
  const LADO = 28, ENTRADAS = 784;
  // Segmentos encendidos por dígito (a b c d e f g), igual que red_neuronal.hpp.
  const SEGMENTOS = ["1111110", "0110000", "1101101", "1111001", "0110011", "1011011", "1011111", "1110000", "1111111", "1111011"];
  let capas = null;

  function decodificar(base64) {
    const bin = typeof atob === "function" ? atob(base64) : Buffer.from(base64, "base64").toString("binary");
    const q = new Int8Array(bin.length);
    for (let i = 0; i < bin.length; i++) q[i] = (bin.charCodeAt(i) << 24) >> 24;
    return q;
  }
  function cargar(pesos) {
    if (!pesos) return false;
    capas = pesos.capas.map(c => ({ entradas: c.entradas, salidas: c.salidas, relu: c.relu, escala: c.escala,
                                     w: decodificar(c.w), b: Float32Array.from(c.b) }));
    return true;
  }
  // (1 × entradas) · (entradas × salidas): una fila de la matriz por cada número de entrada.
  function multiplicar(x, capa) {
    const z = new Float32Array(capa.salidas), w = capa.w, n = capa.salidas;
    for (let k = 0; k < capa.entradas; k++) {
      const xk = x[k];
      if (xk === 0) continue;
      const fila = k * n;
      for (let j = 0; j < n; j++) z[j] += xk * w[fila + j];
    }
    for (let j = 0; j < n; j++) { z[j] = z[j] * capa.escala + capa.b[j]; if (capa.relu && z[j] < 0) z[j] = 0; }
    return z;
  }
  // Devuelve las activaciones de cada capa y las probabilidades (softmax).
  function predecir(x) {
    const t0 = typeof performance !== "undefined" ? performance.now() : 0;
    const activaciones = [];
    let actual = x;
    for (const capa of capas) { actual = multiplicar(actual, capa); activaciones.push(actual); }
    const logits = activaciones[activaciones.length - 1];
    const max = Math.max(...logits);
    const e = Array.from(logits, v => Math.exp(v - max));
    const suma = e.reduce((a, b) => a + b, 0);
    const prob = e.map(v => v / suma);
    const ms = typeof performance !== "undefined" ? performance.now() - t0 : 0;
    let mejor = 0; prob.forEach((p, i) => { if (p > prob[mejor]) mejor = i; });
    return { activaciones, prob, digito: mejor, ms };
  }
  function multiplicacionesPorPrediccion() { return capas ? capas.reduce((a, c) => a + c.entradas * c.salidas, 0) : 0; }

  // ------------------------------------------------- dibujar como en el entrenamiento
  function gauss(rand) { let u = 0, v = 0; while (u === 0) u = rand(); v = rand(); return Math.sqrt(-2 * Math.log(u)) * Math.cos(2 * Math.PI * v); }
  const entero = (rand, a, b) => a + Math.floor(rand() * (b - a + 1));
  // Mismo dibujo que dibujar_digito() en C++. `segs` es una cadena "abcdefg" de 0 y 1.
  function dibujarSegmentos(segs, { ancho = 10, alto = 17, grosor = 2, dx = 0, dy = 0 } = {}) {
    const px = new Float32Array(ENTRADAS);
    const x0 = Math.floor((LADO - ancho) / 2) + dx, y0 = Math.floor((LADO - alto) / 2) + dy, medio = y0 + Math.floor(alto / 2);
    const rect = (xi, yi, xf, yf) => { for (let y = Math.max(0, yi); y <= Math.min(LADO - 1, yf); y++)
      for (let x = Math.max(0, xi); x <= Math.min(LADO - 1, xf); x++) px[y * LADO + x] = 1; };
    const g = grosor - 1, s = segs;
    if (s[0] === "1") rect(x0, y0, x0 + ancho, y0 + g);
    if (s[1] === "1") rect(x0 + ancho - g, y0, x0 + ancho, medio);
    if (s[2] === "1") rect(x0 + ancho - g, medio, x0 + ancho, y0 + alto);
    if (s[3] === "1") rect(x0, y0 + alto - g, x0 + ancho, y0 + alto);
    if (s[4] === "1") rect(x0, medio, x0 + g, y0 + alto);
    if (s[5] === "1") rect(x0, y0, x0 + g, medio);
    if (s[6] === "1") rect(x0, medio - Math.floor(g / 2), x0 + ancho, medio - Math.floor(g / 2) + g);
    return px;
  }
  function digitoAlAzar(digito, rand = Math.random) {
    return dibujarSegmentos(SEGMENTOS[digito], { ancho: entero(rand, 8, 12), alto: entero(rand, 14, 20), grosor: entero(rand, 2, 3),
                                                 dx: entero(rand, -2, 2), dy: entero(rand, -2, 2) });
  }
  function agregarRuido(px, ruido, rand = Math.random) {
    const r = new Float32Array(px.length);
    for (let i = 0; i < px.length; i++) r[i] = px[i] + ruido * gauss(rand);
    return r;
  }
  return { LADO, ENTRADAS, SEGMENTOS, cargar, predecir, multiplicacionesPorPrediccion, dibujarSegmentos, digitoAlAzar, agregarRuido,
           get capas() { return capas; } };
})();
if (typeof module !== "undefined") module.exports = Red;
