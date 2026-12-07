// pruebalo.js — Pestaña 3: multiplicación por bloques en ESTE dispositivo, en tiempo real.
// Cada «empleado» es un Web Worker (un hilo del navegador). Igual que schedule(dynamic)
// de OpenMP: cada empleado toma el siguiente bloque libre cuando termina el suyo.
"use strict";
(function pruebalo() {
  const BLOQUE = 64;
  const nucleos = navigator.hardwareConcurrency || 4;
  const maxEmpleados = Math.max(2, Math.min(16, nucleos));

  // Código de cada empleado. Se convierte en texto para crear el Worker desde un Blob:
  // así funciona también con la página abierta con doble clic (sin servidor).
  function codigoEmpleado() {
    let A = null, B = null, n = 0;
    const ahora = () => performance.timeOrigin + performance.now();
    // C[bloque] = A[filas del bloque, :] · B[:, columnas del bloque]. Para cada fila del
    // bloque se acumula en un renglón local (el "escritorio") mientras se recorren filas
    // de B de corrido, que es lo que la memoria rápida agradece.
    function bloque(fb, cb, T) {
      const i0 = fb * T, j0 = cb * T, h = Math.min(T, n - i0), w = Math.min(T, n - j0);
      const C = new Float32Array(h * w), fila = new Float64Array(w);
      for (let i = 0; i < h; i++) {
        fila.fill(0);
        const filaA = (i0 + i) * n;
        for (let k = 0; k < n; k++) {
          const a = A[filaA + k], filaB = k * n + j0;
          for (let j = 0; j < w; j++) fila[j] += a * B[filaB + j];
        }
        C.set(fila, i * w);
      }
      return C;
    }
    onmessage = (e) => {
      const m = e.data;
      if (m.tipo === "datos") {
        A = m.A; B = m.B; n = m.n;
        bloque(0, 0, Math.min(32, n));  // calentamiento: que el navegador optimice el código antes de medir
        postMessage({ tipo: "listo" });
      } else if (m.tipo === "bloque") {
        const t0 = ahora(); const C = bloque(m.fb, m.cb, m.T); const t1 = ahora();
        postMessage({ tipo: "hecho", fb: m.fb, cb: m.cb, C, t0, t1 }, [C.buffer]);
      } else if (m.tipo === "ingenuo") {
        // Método normal: fila por columna, recorriendo B por columnas (salta en memoria).
        const t0 = ahora(); const C = new Float32Array(n * n);
        for (let i = 0; i < n; i++) for (let j = 0; j < n; j++) {
          let s = 0; for (let k = 0; k < n; k++) s += A[i * n + k] * B[k * n + j]; C[i * n + j] = s;
        }
        postMessage({ tipo: "ingenuo", C, ms: ahora() - t0 }, [C.buffer]);
      }
    };
  }
  const urlEmpleado = URL.createObjectURL(new Blob([`(${codigoEmpleado})()`], { type: "text/javascript" }));

  // ------------------------------------------------------------ estado
  const matrices = {};  // por tamaño: {A, B}
  let pool = [], poolN = 0, corriendo = false;
  let ultima = null;  // última corrida por bloques: {n, k, ms, eventos, C}
  const historial = [];

  function datos(n) {
    if (!matrices[n]) {
      const A = new Float32Array(n * n), B = new Float32Array(n * n);
      for (let i = 0; i < n * n; i++) { A[i] = Math.random() * 2 - 1; B[i] = Math.random() * 2 - 1; }
      matrices[n] = { A, B };
    }
    return matrices[n];
  }
  function terminarPool() { pool.forEach(w => w.terminate()); pool = []; poolN = 0; }
  function prepararPool(k, n) {
    if (pool.length === k && poolN === n) return Promise.resolve();
    terminarPool();
    const { A, B } = datos(n);
    poolN = n;
    pool = Array.from({ length: k }, () => new Worker(urlEmpleado));
    return Promise.all(pool.map(w => new Promise((ok) => {
      w.onmessage = (e) => { if (e.data.tipo === "listo") ok(); };
      w.postMessage({ tipo: "datos", A, B, n });
    })));
  }

  // ------------------------------------------------------------ correr por bloques
  async function correr() {
    if (corriendo) return;
    const n = +$("pr-n").value, k = +$("pr-hilos").value, lado = Math.ceil(n / BLOQUE);
    bloquear(true);
    $("pr-estado").textContent = `preparando ${k} ${k === 1 ? "empleado" : "empleados"}…`;
    await prepararPool(k, n);
    const bloques = [];
    for (let f = 0; f < lado; f++) for (let c = 0; c < lado; c++) bloques.push([f, c]);
    const eventos = [], enProceso = new Map(), C = new Float32Array(n * n);
    let siguiente = 0;
    const inicioAbs = performance.timeOrigin + performance.now(), inicio = performance.now();
    $("pr-rotulo").textContent = `${n}×${n} con ${k} ${k === 1 ? "empleado" : "empleados"}`;

    await new Promise((fin) => {
      const asignar = (w) => {
        if (siguiente >= bloques.length) { enProceso.delete(w); if (!enProceso.size) fin(); return; }
        const [fb, cb] = bloques[siguiente++];
        enProceso.set(w, [fb, cb, w]);
        pool[w].postMessage({ tipo: "bloque", fb, cb, T: BLOQUE });
      };
      pool.forEach((trabajador, w) => {
        trabajador.onmessage = (e) => {
          const m = e.data;
          if (m.tipo !== "hecho") return;
          eventos.push([m.fb, m.cb, w, Math.max(0, m.t0 - inicioAbs), Math.max(0, m.t1 - inicioAbs)]);
          const i0 = m.fb * BLOQUE, j0 = m.cb * BLOQUE, h = Math.min(BLOQUE, n - i0), wd = Math.min(BLOQUE, n - j0);
          for (let i = 0; i < h; i++) C.set(m.C.subarray(i * wd, (i + 1) * wd), (i0 + i) * n + j0);
          asignar(w);
        };
      });
      // Dibujo en vivo: lo terminado se pinta, lo asignado lleva contorno del color del empleado.
      const pintar = () => {
        dibujarBloques($("pr-cv"), lado, eventos, Infinity, [...enProceso.values()]);
        $("pr-estado").textContent = `${eventos.length} de ${bloques.length} bloques · ${fmtTiempo(performance.now() - inicio)}`;
        if (enProceso.size || siguiente < bloques.length) requestAnimationFrame(pintar);
      };
      for (let w = 0; w < k; w++) asignar(w);
      requestAnimationFrame(pintar);
    });

    const ms = performance.now() - inicio;
    dibujarBloques($("pr-cv"), lado, eventos, Infinity);
    $("pr-estado").textContent = `listo en ${fmtTiempo(ms)}`;
    ultima = { n, k, ms, eventos, C, lado };
    historial.push({ n, k, ms, tipo: "bloques" });
    dibujarGantt($("pr-gantt"), eventos, k, ms, Infinity, "empleado");
    mostrarHistorial();
    $("pr-repetir").disabled = false;
    bloquear(false);
  }

  // ------------------------------------------------------------ método normal
  async function ingenuo() {
    if (corriendo) return;
    const n = +$("pr-n").value;
    bloquear(true);
    const { A, B } = datos(n);
    const w = new Worker(urlEmpleado);
    const inicio = performance.now();
    const reloj = setInterval(() => { $("pr-estado").textContent = `método normal (1 empleado, sin bloques)… ${fmtTiempo(performance.now() - inicio)}`; }, 100);
    const r = await new Promise((ok) => {
      w.onmessage = (e) => { if (e.data.tipo === "listo") w.postMessage({ tipo: "ingenuo" }); else if (e.data.tipo === "ingenuo") ok(e.data); };
      w.postMessage({ tipo: "datos", A, B, n });
    });
    clearInterval(reloj); w.terminate();
    let igual = null;
    if (ultima && ultima.n === n) {
      let peor = 0;
      for (let i = 0; i < n * n; i++) peor = Math.max(peor, Math.abs(r.C[i] - ultima.C[i]) / (1 + Math.abs(r.C[i])));
      igual = peor < 1e-3;
    }
    historial.push({ n, k: 1, ms: r.ms, tipo: "ingenuo", igual });
    $("pr-estado").textContent = `método normal: ${fmtTiempo(r.ms)}`;
    mostrarHistorial();
    bloquear(false);
  }

  function mostrarHistorial() {
    const n = +$("pr-n").value;
    const filas = historial.filter(h => h.n === n);
    if (!filas.length) { $("pr-historial").innerHTML = `<p class="nota">Todavía no hay corridas de ${n}×${n}.</p>`; $("pr-conclusion").textContent = ""; return; }
    // La mejor corrida por cantidad de empleados, más el método normal.
    const mejores = new Map();
    for (const h of filas) { const clave = h.tipo === "ingenuo" ? "ingenuo" : h.k; if (!mejores.has(clave) || mejores.get(clave).ms > h.ms) mejores.set(clave, h); }
    const lista = [...mejores.values()].sort((a, b) => b.ms - a.ms);
    const max = lista[0].ms;
    $("pr-historial").innerHTML = lista.map(h => `<div class="fila-h ${h.tipo === "ingenuo" ? "ingenuo" : ""}">
      <span style="text-align:left">${h.tipo === "ingenuo" ? "Método normal" : `${h.k} ${h.k === 1 ? "empleado" : "empleados"}`}</span>
      <div style="width:${Math.max(1, 100 * h.ms / max)}%"></div><span>${fmtTiempo(h.ms)}</span></div>`).join("") +
      `<div class="leyenda"><span><i style="background:var(--s1)"></i>por bloques (nuestro método)</span><span><i style="background:var(--s2)"></i>método normal</span></div>`;
    const uno = mejores.get(1), ing = mejores.get("ingenuo");
    const varios = [...mejores.values()].filter(h => h.tipo === "bloques" && h.k > 1).sort((a, b) => a.ms - b.ms)[0];
    const frases = [];
    if (uno && varios) frases.push(`Con ${varios.k} empleados fue <b>${veces(uno.ms / varios.ms)} más rápido</b> que con 1.`);
    const mejor = [...mejores.values()].filter(h => h.tipo === "bloques").sort((a, b) => a.ms - b.ms)[0];
    if (ing && mejor) frases.push(`Nuestro método (${mejor.k} ${mejor.k === 1 ? "empleado" : "empleados"}) fue <b>${veces(ing.ms / mejor.ms)} más rápido</b> que el método normal` +
      (ing.igual === true ? ", y los resultados coinciden ✓." : ing.igual === false ? ". ⚠ Los resultados no coinciden." : "."));
    if (!varios && uno) frases.push(`Ahora sube los empleados a ${Math.min(maxEmpleados, nucleos)} y vuelve a multiplicar.`);
    if (!ing) frases.push(`Prueba también «Comparar con el método normal».`);
    $("pr-conclusion").innerHTML = frases.join(" ");
  }

  // Repetición en cámara lenta de la última corrida (el tiempo real fue muy rápido para verlo).
  function repetir() {
    if (!ultima || corriendo) return;
    const durPantalla = 5000, inicio = performance.now();
    bloquear(true);
    const cuadro = (ahora) => {
      const t = (ahora - inicio) / durPantalla * ultima.ms;
      dibujarBloques($("pr-cv"), ultima.lado, ultima.eventos, t);
      dibujarGantt($("pr-gantt"), ultima.eventos, ultima.k, ultima.ms, t, "empleado");
      $("pr-estado").textContent = `cámara lenta: ${fmtTiempo(Math.min(t, ultima.ms))} de ${fmtTiempo(ultima.ms)}`;
      if (t < ultima.ms && Visor.activo === "pruebalo") requestAnimationFrame(cuadro);
      else { dibujarBloques($("pr-cv"), ultima.lado, ultima.eventos, Infinity); dibujarGantt($("pr-gantt"), ultima.eventos, ultima.k, ultima.ms, Infinity, "empleado"); bloquear(false); }
    };
    requestAnimationFrame(cuadro);
  }

  function bloquear(si) {
    corriendo = si;
    for (const id of ["pr-correr", "pr-ingenuo", "pr-n", "pr-hilos"]) $(id).disabled = si;
    $("pr-repetir").disabled = si || !ultima;
  }
  function pintarVacio() {
    const n = +$("pr-n").value, lado = Math.ceil(n / BLOQUE);
    if (ultima && ultima.n === n) dibujarBloques($("pr-cv"), lado, ultima.eventos, Infinity);
    else dibujarBloques($("pr-cv"), lado, [], Infinity);
    if (ultima) dibujarGantt($("pr-gantt"), ultima.eventos, ultima.k, ultima.ms, Infinity, "empleado");
  }

  $("pr-hilos").max = maxEmpleados;
  $("pr-n").value = esTactil ? "512" : "1024";
  $("pr-hilos").oninput = () => { $("pr-hilos-v").textContent = $("pr-hilos").value; };
  $("pr-n").onchange = () => { $("pr-rotulo").textContent = "Resultado"; $("pr-estado").textContent = ""; pintarVacio(); mostrarHistorial(); };
  $("pr-correr").onclick = correr;
  $("pr-ingenuo").onclick = ingenuo;
  $("pr-repetir").onclick = repetir;
  $("pr-equipo").textContent = `Este dispositivo dice tener ${nucleos} hilos, así que puedes usar hasta ${maxEmpleados} empleados.` +
    (esTactil ? " En celular conviene empezar con 512." : "");

  Visor.registrar("pruebalo", { mostrar() { if (!corriendo) pintarVacio(); }, ocultar() {} });
})();
