// en_vivo.js — Pestaña 9: se conecta a ./build/en_vivo (el programa en C++) y muestra lo que
// hace mientras lo hace: uso de cada núcleo, GFLOPS por vuelta y la red entrenándose.
// Los datos llegan por Server-Sent Events (EventSource): el servidor los empuja al instante.
"use strict";
(function enVivo() {
  let base = null, estado = null, fuenteCarga = null, fuenteRed = null;

  // ------------------------------------------------------------ conexión
  // Si la página la sirve el propio en_vivo, la API está en el mismo lugar; si se abrió con
  // doble clic (o con otro servidor), se intenta http://localhost:8077.
  function candidatos() {
    const l = [];
    if (location.protocol.startsWith("http")) l.push("");
    if (!(["localhost", "127.0.0.1"].includes(location.hostname) && location.port === "8077")) l.push("http://localhost:8077");
    return l;
  }
  async function probar(b) {
    const ctrl = new AbortController(), t = setTimeout(() => ctrl.abort(), 1500);
    try {
      const r = await fetch(b + "/api/estado", { signal: ctrl.signal, cache: "no-store" });
      return r.ok ? await r.json() : null;
    } catch { return null; } finally { clearTimeout(t); }
  }
  async function conectar() {
    const p = $("vivo-estado");
    p.className = "pastilla"; p.innerHTML = "<i></i>Buscando la laptop…";
    base = null; estado = null;
    for (const b of candidatos()) { const e = await probar(b); if (e && e.hilos) { base = b; estado = e; break; } }
    $("vivo-instrucciones").style.display = estado ? "none" : "block";
    $("vivo-contenido").style.display = estado ? "block" : "none";
    if (!estado) { p.innerHTML = "<i></i>No encuentro el programa en vivo"; return; }
    p.className = "pastilla ok";
    p.innerHTML = `<i></i>Conectado: ${estado.cpu}, ${estado.hilos} hilos, laptop ${estado.corriente}`;
    for (const id of ["vivo-hilos", "vivo-red-hilos", "vivo-traza-hilos"]) $(id).max = estado.hilos;
    for (const id of ["vivo-hilos", "vivo-red-hilos"]) { $(id).value = estado.hilos; $(id + "-v").textContent = estado.hilos; }
    crearNucleos($("vivo-nucleos"), estado.hilos); crearNucleos($("vivo-red-nucleos"), estado.hilos);
    grafGflops(); grafRed();
  }
  $("vivo-reintentar").onclick = conectar;
  for (const id of ["vivo-hilos", "vivo-red-hilos", "vivo-traza-hilos"]) $(id).oninput = () => { $(id + "-v").textContent = $(id).value; };
  $("vivo-n").onchange = () => { $("vivo-n-txt").textContent = `${$("vivo-n").value}×${$("vivo-n").value}`; };

  // ------------------------------------------------------------ barras de núcleos
  function crearNucleos(cont, n) {
    cont.innerHTML = Array.from({ length: n }, (_, i) => `<div class="nucleo"><div class="tubo"><div style="height:0%"></div></div><span>${i + 1}</span></div>`).join("");
  }
  function pintarNucleos(cont, usos) {
    const tubos = cont.querySelectorAll(".tubo div"), etiquetas = cont.querySelectorAll(".nucleo span");
    usos.forEach((u, i) => { if (tubos[i]) { tubos[i].style.height = u + "%"; tubos[i].style.opacity = u > 50 ? 1 : 0.55; etiquetas[i].textContent = `${u}%`; } });
  }
  const apagarNucleos = (cont) => pintarNucleos(cont, Array.from(cont.querySelectorAll(".tubo"), () => 0));

  // ------------------------------------------------------------ 1. núcleos trabajando
  let vueltas = [];
  const historial = [];
  function grafGflops() {
    const maxT = Math.max(6, ...vueltas.map(v => v.t)), maxG = Math.max(20, ...vueltas.map(v => v.gflops));
    lineas($("vivo-g-gflops"), { xs: [0, maxT], xMin: 0, xMax: maxT, ticksX: ticksLin(0, maxT, 6), yMax: Math.ceil(maxG * 1.15 / 20) * 20,
      xEtiqueta: "segundos", fmtX: (v) => fmt(v, 0), fmtY: (v) => fmt(v, 0), alto: 200,
      series: [{ nombre: "GFLOPS", color: SERIES()[0], marcas: vueltas.length < 40, puntos: vueltas.map(v => [v.t, v.gflops]) }] });
  }
  function pintarHistorial() {
    if (!historial.length) return;
    const max = Math.max(...historial.map(h => h.gflops));
    $("vivo-historial").innerHTML = historial.map(h => `<div class="fila-h"><span style="text-align:left">${h.hilos} ${h.hilos === 1 ? "hilo" : "hilos"} · ${h.n}</span>
      <div style="width:${100 * h.gflops / max}%"></div><span>${fmt(h.gflops, 0)} GFLOPS</span></div>`).join("");
    const uno = historial.filter(h => h.hilos === 1).at(-1), todos = historial.filter(h => h.hilos > 1).sort((a, b) => b.gflops - a.gflops)[0];
    if (uno && todos) $("vivo-historial").insertAdjacentHTML("beforeend", `<p class="nota">Con ${todos.hilos} hilos calcula <b>${veces(todos.gflops / uno.gflops)} más rápido</b> que con 1.</p>`);
  }
  $("vivo-carga").onclick = () => {
    if (fuenteCarga) return;
    const n = +$("vivo-n").value, hilos = +$("vivo-hilos").value;
    vueltas = []; grafGflops();
    $("vivo-carga").disabled = true;
    $("vivo-carga-reloj").textContent = "arrancando…";
    let terminado = false;
    fuenteCarga = new EventSource(`${base}/api/carga?n=${n}&hilos=${hilos}&segundos=6`);
    fuenteCarga.addEventListener("nucleos", (e) => pintarNucleos($("vivo-nucleos"), JSON.parse(e.data)));
    fuenteCarga.addEventListener("vuelta", (e) => {
      const v = JSON.parse(e.data); vueltas.push(v); grafGflops();
      $("vivo-carga-reloj").textContent = `vuelta ${v.vuelta}: ${fmtTiempo(v.ms)} · ${fmt(v.gflops, 0)} GFLOPS`;
    });
    const cerrar = (mensaje) => {
      fuenteCarga?.close(); fuenteCarga = null; $("vivo-carga").disabled = false; apagarNucleos($("vivo-nucleos"));
      if (mensaje) $("vivo-carga-reloj").textContent = mensaje;
    };
    fuenteCarga.addEventListener("fin", () => {
      terminado = true;
      const utiles = vueltas.length > 2 ? vueltas.slice(1) : vueltas;  // la primera vuelta despierta a los hilos
      const g = utiles.reduce((a, v) => a + v.gflops, 0) / Math.max(1, utiles.length);
      if (vueltas.length) historial.push({ hilos, n, gflops: g });
      pintarHistorial();
      cerrar(`listo: ${vueltas.length} multiplicaciones de ${n}×${n}, ${fmt(g, 0)} GFLOPS en promedio`);
    });
    fuenteCarga.onerror = () => { if (!terminado) cerrar("Se cortó la conexión o la laptop está ocupada con otro cálculo."); };
  };

  // ------------------------------------------------------------ 2. entrenar en vivo
  let perdidas = [], exactitudes = [], info = null;
  function grafRed() {
    const ep = info ? info.epocas : +$("vivo-epocas").value;
    const xs = Array.from({ length: ep + 1 }, (_, i) => i);
    lineas($("vivo-g-perdida"), { xs, xMin: 0, xMax: ep, yMax: 2.5, xEtiqueta: "ronda", fmtY: (v) => fmt(v, 1), alto: 200,
      series: [{ nombre: "pérdida", color: SERIES()[0], marcas: false, puntos: perdidas }] });
    lineas($("vivo-g-exactitud"), { xs, xMin: 0, xMax: ep, yMax: 100, xEtiqueta: "ronda", fmtY: (v) => fmt(v, 0), alto: 200,
      series: [{ nombre: "aciertos de cada 100", color: SERIES()[1], puntos: exactitudes }] });
  }
  let pendienteRed = false;
  const programarRed = () => { if (!pendienteRed) { pendienteRed = true; requestAnimationFrame(() => { pendienteRed = false; grafRed(); }); } };
  $("vivo-entrenar").onclick = () => {
    if (fuenteRed) return;
    const hilos = +$("vivo-red-hilos").value, epocas = +$("vivo-epocas").value;
    perdidas = []; exactitudes = []; info = null; grafRed();
    $("vivo-entrenar").disabled = true; $("vivo-detener").disabled = false;
    $("vivo-red-reloj").textContent = "preparando…";
    let terminado = false;
    const inicio = performance.now();
    fuenteRed = new EventSource(`${base}/api/entrenar?hilos=${hilos}&epocas=${epocas}`);
    fuenteRed.addEventListener("inicio", (e) => { info = JSON.parse(e.data); exactitudes = [[0, info.exactitud_inicial]]; programarRed(); });
    fuenteRed.addEventListener("nucleos", (e) => pintarNucleos($("vivo-red-nucleos"), JSON.parse(e.data)));
    fuenteRed.addEventListener("paso", (e) => {
      const p = JSON.parse(e.data);
      perdidas.push([p.paso / info.pasos_por_epoca, p.perdida]); programarRed();
      $("vivo-red-reloj").textContent = `paso ${p.paso} de ${info.pasos_por_epoca * info.epocas}: ${fmt(p.ms, 1)} ms, ${fmt(100 * p.ms_multiplicar / p.ms, 0)} % multiplicando matrices`;
    });
    fuenteRed.addEventListener("epoca", (e) => { const r = JSON.parse(e.data); exactitudes.push([r.epoca, r.prueba]); programarRed(); });
    const cerrar = (mensaje) => {
      fuenteRed?.close(); fuenteRed = null;
      $("vivo-entrenar").disabled = false; $("vivo-detener").disabled = true; apagarNucleos($("vivo-red-nucleos"));
      if (mensaje) $("vivo-red-reloj").textContent = mensaje;
    };
    fuenteRed.addEventListener("fin", (e) => {
      terminado = true;
      const r = JSON.parse(e.data), ultima = exactitudes.at(-1);
      cerrar(`listo en ${tiempoEnPalabras(r.s * 1000)} con ${hilos} ${hilos === 1 ? "hilo" : "hilos"}: acierta ${fmt(ultima[1], 0)} de cada 100`);
    });
    fuenteRed.onerror = () => { if (!terminado) cerrar("Se cortó la conexión o la laptop está ocupada con otro cálculo."); };
    $("vivo-detener").onclick = () => { terminado = true; cerrar(`detenido a los ${tiempoEnPalabras(performance.now() - inicio)}`); };
  };

  // ------------------------------------------------------------ 3. grabar una traza ahora
  $("vivo-traza").onclick = async () => {
    const n = +$("vivo-traza-n").value, hilos = +$("vivo-traza-hilos").value;
    $("vivo-traza").disabled = true; $("vivo-traza-reloj").textContent = "la laptop está multiplicando…";
    try {
      const r = await fetch(`${base}/api/traza?n=${n}&hilos=${hilos}`, { cache: "no-store" });
      const t = await r.json();
      if (!r.ok) throw new Error(t.error || "error");
      Hilos.cargar(t, `⚡ <b>Grabado en vivo</b> hace un momento en la laptop: ${n}×${n} con 1 hilo (${fmtTiempo(t.corridas[0].tiempo_ms)}) y con ${hilos} hilos (${fmtTiempo(t.corridas.at(-1).tiempo_ms)}). Toca «Reproducir».`);
      $("vivo-traza-reloj").textContent = "";
      Visor.mostrarPestana("hilos");
    } catch (err) {
      $("vivo-traza-reloj").textContent = `No se pudo: ${err.message}`;
    } finally { $("vivo-traza").disabled = false; }
  };

  let yaBusco = false;
  Visor.registrar("envivo", {
    mostrar(redimension) { if (!yaBusco) { yaBusco = true; conectar(); } else if (redimension && estado) { grafGflops(); grafRed(); } },
  });
})();
