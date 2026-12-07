// graficas.js — Pestañas 4 (¿cuánto más rápido?), 5 (la red aprende) y 8 (tarjeta gráfica):
// todo con los datos que midió ./build/visor.
"use strict";
(function graficas() {
  if (!D) return;

  // ================================================================ 4. rapidez
  const iv = D.ingenuo_vs_cpu, E = D.escalamiento;
  const ultimo = iv[iv.length - 1];
  const r8 = E.filter(r => r.hilos === 8 && r.n >= 1024), r16 = E.filter(r => r.hilos === D.maquina.hilos && r.n >= 1024);
  const prom = (lista) => lista.reduce((a, r) => a + r.speedup, 0) / Math.max(1, lista.length);
  $("rapidez-resumen").innerHTML = `Izquierda: el método normal contra nuestro programa. Con tablas de ${ultimo.n}×${ultimo.n} el
    normal tarda <b>${tiempoEnPalabras(ultimo.ingenuo_s * 1000)}</b> y el nuestro <b>${tiempoEnPalabras(ultimo.cpu_s * 1000)}</b>:
    <b>${veces(ultimo.ingenuo_s / ultimo.cpu_s)} más rápido</b>. Derecha: cuánto ayuda cada <span class="t" data-t="hilo">hilo</span>
    extra. La línea punteada es lo ideal (con 8 hilos, 8 veces más rápido); la realidad se queda abajo.`;
  function rapidez() {
    const S = SERIES();
    barras($("g-ingenuo"), {
      categorias: iv.map(r => r.n), catEtiqueta: (n) => `${n}×${n}`,
      series: [{ nombre: "Método normal (1 hilo)", color: S[1], valores: iv.map(r => r.ingenuo_s * 1000) },
               { nombre: `Nuestro programa (${D.maquina.hilos} hilos + bloques)`, color: S[0], valores: iv.map(r => r.cpu_s * 1000) }],
      etiquetas: iv.map(r => `${veces(r.ingenuo_s / r.cpu_s)} más rápido`),
    });
    tabla($("t-ingenuo"), ["tamaño", "método normal", "nuestro programa", "mejora", "GFLOPS normal", "GFLOPS nuestro"],
      iv.map(r => [`${r.n}×${r.n}`, fmtTiempo(r.ingenuo_s * 1000), fmtTiempo(r.cpu_s * 1000), veces(r.ingenuo_s / r.cpu_s), fmt(r.gflops_ingenuo, 2), fmt(r.gflops_cpu, 1)]));
    const ns = [...new Set(E.map(r => r.n))], hs = [...new Set(E.map(r => r.hilos))];
    const ySup = Math.max(hs[hs.length - 1], ...E.map(r => r.speedup));
    lineas($("g-speedup"), {
      xs: hs, xLog: true, yMax: Math.ceil(ySup / 2) * 2, xEtiqueta: "hilos", fmtY: (v) => `${fmt(v, v < 10 ? 1 : 0)}×`,
      series: [...ns.map((n, i) => ({ nombre: `${n}×${n}`, color: S[i], puntos: E.filter(r => r.n === n).map(r => [r.hilos, r.speedup]) })),
               { nombre: "ideal", color: css("--texto-2"), guion: true, marcas: false, puntos: hs.map(h => [h, h]) }],
    });
    tabla($("t-escalamiento"), ["tamaño", "hilos", "tiempo", "GFLOPS", "veces más rápido", "aprovechamiento"],
      E.map(r => [`${r.n}×${r.n}`, r.hilos, fmtTiempo(r.tiempo_ms), fmt(r.gflops, 1), fmt(r.speedup, 2), `${fmt(100 * r.speedup / r.hilos, 0)} %`]));
  }
  $("nota-rapidez").innerHTML = `Con 8 hilos (uno por núcleo) fue ~${veces(prom(r8))} más rápido: se aprovecha cerca del
    ${fmt(100 * prom(r8) / 8, 0)} % de lo ideal. Con ${D.maquina.hilos} hilos, ~${veces(prom(r16))}: los hilos 9 a 16 comparten
    los mismos 8 <span class="t" data-t="nucleo">núcleos</span>, así que ayudan menos. Con tablas chicas (256×256) hay pocos
    bloques y repartirlos cuesta casi tanto como calcularlos.`;
  Visor.registrar("rapidez", { mostrar: rapidez });

  // ================================================================ 5. red neuronal
  const R = D.red, des = R.desglose;
  $("red-lead").innerHTML = `Una <span class="t" data-t="red">red neuronal</span> con ${fmtEntero(R.parametros)} números ajustables
    (<span class="t" data-t="pesos">pesos</span>) aprende a leer dígitos del 0 al 9 en imágenes de 28×28 puntos, viendo
    ${fmtEntero(R.ejemplos_entrenamiento)} ejemplos. Cada paso de aprendizaje son <b>8 multiplicaciones de matrices</b>: 3 para
    adivinar y 5 para corregirse. Todas con nuestro programa. Al principio atina ${fmt(R.exactitud_inicial, 0)} de cada 100 (al
    azar); al final, <b>${fmt(R.exactitud_final, 0)} de cada 100</b>.`;
  const pasosPorEpoca = R.perdida_paso.length / R.epocas.length;
  const perdidaMax = Math.ceil(Math.max(...R.perdida_paso) * 2) / 2;
  const epocas = R.epocas.map(e => e.epoca);
  let pasosVisibles = R.perdida_paso.length, animandoRed = false;
  function pintarRed() {
    const S = SERIES(), hasta = pasosVisibles;
    const puntos = R.perdida_paso.slice(0, hasta).map((p, i) => [(i + 1) / pasosPorEpoca, p]);
    lineas($("g-perdida"), { xs: [0, ...epocas], ticksX: [0, ...epocas], xMin: 0, xMax: epocas.length, yMax: perdidaMax,
      xEtiqueta: "ronda de práctica", fmtY: (v) => fmt(v, 1), alto: 220,
      series: [{ nombre: "pérdida", color: S[0], marcas: false, puntos: puntos.length ? puntos : [[0, R.perdida_paso[0]]] }] });
    const hechas = Math.floor(hasta / pasosPorEpoca);
    const ent = [[0, R.exactitud_inicial], ...R.epocas.slice(0, hechas).map(e => [e.epoca, e.exactitud_entrenamiento])];
    const pru = [[0, R.exactitud_inicial], ...R.epocas.slice(0, hechas).map(e => [e.epoca, e.exactitud_prueba])];
    lineas($("g-exactitud"), { xs: [0, ...epocas], xMin: 0, xMax: epocas.length, yMax: 100, xEtiqueta: "ronda de práctica",
      fmtY: (v) => `${fmt(v, 0)}`, alto: 220,
      series: [{ nombre: "imágenes de práctica", color: S[0], puntos: ent }, { nombre: "imágenes nunca vistas", color: S[1], puntos: pru }] });
    $("reloj-red").textContent = hasta < R.perdida_paso.length ? `paso ${hasta} de ${R.perdida_paso.length}` :
      `${R.perdida_paso.length} pasos · ${fmtEntero(R.perdida_paso.length * 8)} multiplicaciones de matrices`;
  }
  $("btn-red").onclick = () => {
    if (animandoRed) return;
    animandoRed = true; pasosVisibles = 0;
    const tic = () => {
      if (Visor.activo !== "red") { animandoRed = false; pasosVisibles = R.perdida_paso.length; return; }
      pasosVisibles = Math.min(R.perdida_paso.length, pasosVisibles + 4); pintarRed();
      if (pasosVisibles < R.perdida_paso.length) setTimeout(tic, 30); else animandoRed = false;
    };
    tic();
  };

  const fracT = des.multiplicar_s / des.epoca_s;
  const fracO = des.flops_multiplicar_paso / (des.flops_multiplicar_paso + des.flops_resto_paso);
  function desglose() {
    const S = SERIES();
    const barra = (frac, txtA, txtB) => `<div class="barra"><div style="flex:${frac};background:${S[0]}">${txtA}</div><div style="flex:${1 - frac};background:${S[1]}">${txtB}</div></div>`;
    $("desglose").innerHTML = `
      <div class="nota" style="margin:0">De todas las <b>cuentas</b> de un paso de aprendizaje:</div>
      ${barra(fracO, `multiplicar matrices: ${fmt(100 * fracO, 1)} %`, "")}
      <div class="nota" style="margin:12px 0 0">Del <b>tiempo</b> de una ronda (${tiempoEnPalabras(des.epoca_s * 1000)}):</div>
      ${barra(fracT, `multiplicar ${fmt(100 * fracT, 0)} %`, `lo demás ${fmt(100 * (1 - fracT), 0)} %`)}
      <div class="leyenda"><span><i style="background:${S[0]}"></i>multiplicar matrices</span><span><i style="background:${S[1]}"></i>lo demás (sumar, comparar, actualizar pesos)</span></div>
      <p style="margin:14px 0 0">Con el método normal, cada ronda tardaría <b>~${tiempoEnPalabras(des.epoca_ingenua_estimada_s * 1000)}</b>;
        con nuestro programa, <b>${tiempoEnPalabras(des.epoca_s * 1000)}</b>: <b>${veces(des.epoca_ingenua_estimada_s / des.epoca_s)} más rápido</b>.
        Las ${R.epocas.length} rondas pasan de ~${tiempoEnPalabras(des.epoca_ingenua_estimada_s * R.epocas.length * 1000)} a ${tiempoEnPalabras(des.epoca_s * R.epocas.length * 1000)}.</p>
      <p class="nota">¿Por qué «lo demás» se lleva el ${fmt(100 * (1 - fracT), 0)} % del tiempo si son sólo el ${fmt(100 * (1 - fracO), 1)} % de las cuentas?
        Son cuentas sencillas que mueven muchos datos. Como multiplicar ya es muy rápido, ahora eso es lo que frena
        (<span class="t" data-t="amdahl">ley de Amdahl</span>).</p>`;
    Visor.prepararTerminos?.($("desglose"));
  }

  function muestras() {
    if ($("digitos").childElementCount) return;
    const oscuro = matchMedia("(prefers-color-scheme: dark)").matches;
    for (const mtr of R.muestras) {
      const div = document.createElement("div"), ok = mtr.etiqueta === mtr.prediccion;
      div.className = `digito ${ok ? "bien" : "mal"}`;
      const cv = document.createElement("canvas"); cv.width = 28; cv.height = 28;
      const img = cv.getContext("2d").createImageData(28, 28);
      mtr.pixeles.forEach((v, i) => { const g = oscuro ? v : 255 - v; img.data.set([g, g, g, 255], i * 4); });
      cv.getContext("2d").putImageData(img, 0, 0);
      div.appendChild(cv);
      div.insertAdjacentHTML("beforeend", `<div>${ok ? "✓" : "✗"} <b>${mtr.prediccion}</b> · ${fmt(100 * mtr.confianza, 0)} %</div>`);
      conTip(div, `Era un <b>${mtr.etiqueta}</b>; la red dijo <b>${mtr.prediccion}</b> (segura al ${fmt(100 * mtr.confianza, 0)} %)`);
      $("digitos").appendChild(div);
    }
    const neg = css("--div-neg"), mid = css("--div-mid"), pos = css("--div-pos");
    const rgb = (h) => [16, 8, 0].map(s => (parseInt(h.slice(1), 16) >> s) & 255);
    const [N, M, P] = [rgb(neg), rgb(mid), rgb(pos)];
    for (const w of R.neuronas_capa1) {
      const cv = document.createElement("canvas"); cv.width = 28; cv.height = 28;
      const img = cv.getContext("2d").createImageData(28, 28);
      w.forEach((v, i) => { const t = Math.min(1, Math.abs(v) / 127), o = v < 0 ? N : P;
        img.data.set([0, 1, 2].map(c => Math.round(M[c] * (1 - t) + o[c] * t)).concat(255), i * 4); });
      cv.getContext("2d").putImageData(img, 0, 0);
      $("neuronas").appendChild(cv);
    }
  }

  function confusion() {
    const cv = $("cv-confusion"), C = R.confusion, k = C.length;
    const lado = Math.min(420, cv.clientWidth);
    const { ctx } = prepararCanvas(cv, lado);
    const m = 26, celda = (lado - m) / k;
    const c0 = css("--seq-0"), c1 = css("--seq-1");
    const mezcla = (t) => { const a = parseInt(c0.slice(1), 16), b = parseInt(c1.slice(1), 16);
      const ch = (s) => Math.round(((a >> s) & 255) * (1 - t) + ((b >> s) & 255) * t); return `rgb(${ch(16)},${ch(8)},${ch(0)})`; };
    ctx.font = "11px system-ui"; ctx.textAlign = "center"; ctx.textBaseline = "middle";
    for (let i = 0; i < k; i++) {
      const total = C[i].reduce((a, b) => a + b, 0);
      ctx.fillStyle = css("--texto-2"); ctx.fillText(i, m / 2, m + i * celda + celda / 2); ctx.fillText(i, m + i * celda + celda / 2, m / 2);
      for (let j = 0; j < k; j++) {
        const t = total ? C[i][j] / total : 0;
        ctx.fillStyle = mezcla(Math.sqrt(t)); ctx.fillRect(m + j * celda + 1, m + i * celda + 1, celda - 2, celda - 2);
        if (C[i][j] && celda > 22) { ctx.fillStyle = Math.sqrt(t) > 0.55 ? css("--superficie") : css("--texto"); ctx.fillText(C[i][j], m + j * celda + celda / 2, m + i * celda + celda / 2); }
      }
    }
    if (!cv.classList.contains("con-tip")) conTip(cv, (e) => {
      const r = cv.getBoundingClientRect(), l = Math.min(420, cv.clientWidth), cel = (l - m) / k;
      const j = Math.floor((e.clientX - r.left - m) / cel), i = Math.floor((e.clientY - r.top - m) / cel);
      if (i < 0 || j < 0 || i >= k || j >= k) return "Fila: dígito real · columna: lo que dijo la red";
      return i === j ? `<b>${i}</b> bien leído: ${C[i][j]} imágenes` : `Era <b>${i}</b> y dijo <b>${j}</b>: ${C[i][j]} imágenes`;
    });
  }
  Visor.registrar("red", { mostrar() { pintarRed(); desglose(); muestras(); confusion(); } });

  // ================================================================ 8. GPU simulada
  function gpu() {
    const S = SERIES(), G = D.gpu;
    barras($("g-gpu"), {
      categorias: G.map(r => r.n), catEtiqueta: (n) => `${n}×${n}`, base: 1000, alto: 300,
      series: [{ nombre: `Laptop medida (${D.maquina.hilos} hilos)`, color: S[0], valores: G.map(r => r.cpu_ms) },
               { nombre: "T4 total estimado (cálculo + copiar datos)", color: S[1], valores: G.map(r => r.gpu_total_ms), rayado: true },
               { nombre: "T4 sólo cálculo, estimado", color: S[2], valores: G.map(r => r.gpu_kernel_ms), rayado: true }],
      etiquetas: G.map(r => `${veces(r.cpu_ms / r.gpu_total_ms)} (estimado)`),
    });
    tabla($("t-gpu"), ["tamaño", "laptop medida", "T4 total (estimado)", "T4 cálculo (estimado)", "copiar datos (estimado)", "laptop / T4"],
      G.map(r => [`${r.n}×${r.n}`, fmtTiempo(r.cpu_ms), fmtTiempo(r.gpu_total_ms), fmtTiempo(r.gpu_kernel_ms), fmtTiempo(r.gpu_pcie_ms), veces(r.cpu_ms / r.gpu_total_ms)]));
  }
  Visor.registrar("gpu", { mostrar: gpu });
})();
