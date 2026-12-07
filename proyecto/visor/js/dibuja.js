// dibuja.js — Pestaña 6: dibuja un dígito (o toca segmentos) y la red entrenada lo lee
// en tiempo real con 3 multiplicaciones de matrices. Muestra lo que "ve" cada capa.
"use strict";
(function dibuja() {
  const hayRed = Red.cargar(window.PESOS || null);
  if (!hayRed) {
    $("dg-respuesta").innerHTML = "Falta <code>visor/pesos.js</code>: corre <code>./build/visor</code> para exportar la red entrenada.";
    return;
  }
  const LADO = Red.LADO;
  let modo = "segmentos";
  const encendidos = [false, false, false, false, false, false, false];
  let trazos = [], trazo = null, imagenFija = null, etiquetaFija = null;
  let ruidoCampo = new Float32Array(LADO * LADO), pendiente = false;

  // ------------------------------------------------------------ display de 7 segmentos (tocable)
  // Caja del dígito: x 80..200, y 30..250, grosor 22. Orden a b c d e f g.
  (function construirSegmentos() {
    const x0 = 80, x1 = 200, y0 = 30, y1 = 250, ym = (y0 + y1) / 2, g = 22, p = g / 2;
    const hor = (y) => `${x0 + p},${y} ${x0 + g},${y - p} ${x1 - g},${y - p} ${x1 - p},${y} ${x1 - g},${y + p} ${x0 + g},${y + p}`;
    const ver = (x, ya, yb) => `${x},${ya + p} ${x + p},${ya + g} ${x + p},${yb - g} ${x},${yb - p} ${x - p},${yb - g} ${x - p},${ya + g}`;
    const formas = [hor(y0 + p), ver(x1 - p, y0 + p, ym), ver(x1 - p, ym, y1 - p), hor(y1 - p), ver(x0 + p, ym, y1 - p), ver(x0 + p, y0 + p, ym), hor(ym)];
    const nombres = ["arriba", "arriba a la derecha", "abajo a la derecha", "abajo", "abajo a la izquierda", "arriba a la izquierda", "en medio"];
    $("segmentos").innerHTML = formas.map((f, i) => `<polygon points="${f}" data-s="${i}" aria-label="segmento ${nombres[i]}"></polygon>`).join("");
    for (const pol of $("segmentos").querySelectorAll("polygon")) {
      pol.addEventListener("click", () => {
        const i = +pol.dataset.s;
        encendidos[i] = !encendidos[i];
        pol.classList.toggle("on", encendidos[i]);
        etiquetaFija = null; programar();
      });
    }
  })();

  // ------------------------------------------------------------ dibujo a mano
  const lienzo = $("lienzo");
  function pintarLienzo() {
    if (!lienzo.clientWidth) return;
    const { ctx, ancho } = prepararCanvas(lienzo, lienzo.clientWidth);
    ctx.fillStyle = "#000"; ctx.fillRect(0, 0, ancho, ancho);
    if (imagenFija) {  // un dígito del entrenamiento: se muestra pixelado tal cual
      const celda = ancho / LADO;
      for (let i = 0; i < LADO * LADO; i++) {
        const v = Math.max(0, Math.min(1, imagenFija[i])), g = Math.round(255 * v);
        if (g) { ctx.fillStyle = `rgb(${g},${g},${g})`; ctx.fillRect((i % LADO) * celda, Math.floor(i / LADO) * celda, celda + 0.5, celda + 0.5); }
      }
      return;
    }
    ctx.strokeStyle = "#fff"; ctx.fillStyle = "#fff"; ctx.lineCap = "round"; ctx.lineJoin = "round"; ctx.lineWidth = ancho / 16;
    for (const t of trazos) {
      if (t.length === 1) { ctx.beginPath(); ctx.arc(t[0][0] * ancho, t[0][1] * ancho, ancho / 32, 0, 7); ctx.fill(); continue; }
      ctx.beginPath(); t.forEach(([x, y], i) => i ? ctx.lineTo(x * ancho, y * ancho) : ctx.moveTo(x * ancho, y * ancho)); ctx.stroke();
    }
    if (!trazos.length) {
      ctx.fillStyle = "#777"; ctx.font = `${Math.round(ancho / 18)}px system-ui`; ctx.textAlign = "center";
      ctx.fillText("Dibuja aquí un número", ancho / 2, ancho / 2);
    }
  }
  const punto = (e) => { const r = lienzo.getBoundingClientRect(); return [(e.clientX - r.left) / r.width, (e.clientY - r.top) / r.height]; };
  lienzo.addEventListener("pointerdown", (e) => {
    e.preventDefault(); lienzo.setPointerCapture(e.pointerId);
    if (imagenFija) { imagenFija = null; etiquetaFija = null; trazos = []; }
    trazo = [punto(e)]; trazos.push(trazo); pintarLienzo(); programar();
  });
  lienzo.addEventListener("pointermove", (e) => { if (!trazo) return; trazo.push(punto(e)); pintarLienzo(); programar(); });
  const soltar = () => { trazo = null; };
  lienzo.addEventListener("pointerup", soltar); lienzo.addEventListener("pointercancel", soltar);

  // Convierte los trazos a 28×28 como los dígitos del entrenamiento: el dibujo se estira a
  // una caja de 10×17 puntos centrada, con trazo de ~2.5 puntos. La red aprendió con dígitos
  // de reloj digital, donde el 1 es una raya del lado derecho; una raya sola se pone ahí.
  const chico = document.createElement("canvas"); chico.width = LADO; chico.height = LADO;
  const ctxChico = chico.getContext("2d", { willReadFrequently: true });
  function trazosAImagen() {
    const px = new Float32Array(LADO * LADO);
    const pts = trazos.flat();
    if (!pts.length) return px;
    const xs = pts.map(p => p[0]), ys = pts.map(p => p[1]);
    const x0 = Math.min(...xs), x1 = Math.max(...xs), y0 = Math.min(...ys), y1 = Math.max(...ys);
    const bw = Math.max(x1 - x0, 1e-3), bh = Math.max(y1 - y0, 1e-3);
    const H = 17, W = 10, arriba = (LADO - H) / 2, izq = (LADO - W) / 2;
    const esRaya = bw / bh < 0.3;
    const mx = esRaya ? (x) => izq + W - 1 - (x1 - x) / bh * H : (x) => izq + (x - x0) / bw * W;
    const my = (y) => arriba + (y - y0) / bh * H;
    ctxChico.fillStyle = "#000"; ctxChico.fillRect(0, 0, LADO, LADO);
    ctxChico.strokeStyle = "#fff"; ctxChico.fillStyle = "#fff"; ctxChico.lineWidth = 2.4; ctxChico.lineCap = "round"; ctxChico.lineJoin = "round";
    for (const t of trazos) {
      ctxChico.beginPath();
      if (t.length === 1) { ctxChico.arc(mx(t[0][0]), my(t[0][1]), 1.2, 0, 7); ctxChico.fill(); continue; }
      t.forEach(([x, y], i) => i ? ctxChico.lineTo(mx(x), my(y)) : ctxChico.moveTo(mx(x), my(y)));
      ctxChico.stroke();
    }
    const d = ctxChico.getImageData(0, 0, LADO, LADO).data;
    for (let i = 0; i < LADO * LADO; i++) px[i] = Math.min(1, d[i * 4] / 255 * 1.25);
    return px;
  }

  // ------------------------------------------------------------ predecir y mostrar
  function imagenActual() {
    let px;
    if (imagenFija) px = imagenFija;
    else if (modo === "segmentos") px = Red.dibujarSegmentos(encendidos.map(e => e ? "1" : "0").join(""));
    else px = trazosAImagen();
    const ruido = +$("dg-ruido").value / 100;
    if (!ruido) return px;
    const r = new Float32Array(px.length);
    for (let i = 0; i < px.length; i++) r[i] = px[i] + ruido * ruidoCampo[i];
    return r;
  }
  function nuevoRuido() {
    for (let i = 0; i < ruidoCampo.length; i++) { let u = 0; while (!u) u = Math.random(); ruidoCampo[i] = Math.sqrt(-2 * Math.log(u)) * Math.cos(2 * Math.PI * Math.random()); }
  }
  function programar() { if (!pendiente) { pendiente = true; requestAnimationFrame(() => { pendiente = false; actualizar(); }); } }

  function mapa(valores, ancho, alto, escalaCss) {
    const cv = document.createElement("canvas"); cv.width = ancho; cv.height = alto;
    cv.style.width = ancho * escalaCss + "px"; cv.style.height = alto * escalaCss + "px";
    const ctx = cv.getContext("2d"), img = ctx.createImageData(ancho, alto);
    let max = 1e-6; for (const v of valores) max = Math.max(max, Math.abs(v));
    const [r, g, b] = [16, 8, 0].map(s => (parseInt(css("--acento").slice(1), 16) >> s) & 255);
    valores.forEach((v, i) => { const t = Math.max(0, v) / max; img.data.set([r * t, g * t, b * t, 255].map(Math.round), i * 4); });
    ctx.putImageData(img, 0, 0);
    return cv;
  }
  function entrada(px, escalaCss) {
    const cv = document.createElement("canvas"); cv.width = LADO; cv.height = LADO;
    cv.style.width = cv.style.height = LADO * escalaCss + "px";
    const ctx = cv.getContext("2d"), img = ctx.createImageData(LADO, LADO);
    px.forEach((v, i) => { const g = Math.round(255 * Math.max(0, Math.min(1, v))); img.data.set([g, g, g, 255], i * 4); });
    ctx.putImageData(img, 0, 0);
    return cv;
  }

  function actualizar() {
    const px = imagenActual();
    const vacio = !px.some(v => v > 0.3);
    const r = Red.predecir(px);
    const [h1, h2] = r.activaciones;
    const escala = Math.min(3, ($("dg-capas").clientWidth || 400) / 160);
    const capas = $("dg-capas");
    capas.innerHTML = "";
    const capa = (cv, texto) => { const d = document.createElement("div"); d.className = "capa"; d.appendChild(cv); d.insertAdjacentHTML("beforeend", texto); capas.appendChild(d); };
    const flecha = (texto) => capas.insertAdjacentHTML("beforeend", `<div class="flecha"><b>→</b>${texto}</div>`);
    capa(entrada(px, escala), "lo que ve<br>784 números");
    flecha("× matriz<br>784×512");
    capa(mapa(h1, 32, 16, escala * 0.9), "capa 1<br>512 neuronas");
    flecha("× matriz<br>512×256");
    capa(mapa(h2, 16, 16, escala * 0.9), "capa 2<br>256 neuronas");
    flecha("× matriz<br>256×10");
    const orden = r.prob.map((p, i) => [p, i]).sort((a, b) => b[0] - a[0]);
    $("dg-probs").innerHTML = r.prob.map((p, i) => `<span>${i}</span><div class="b"><div class="${i === r.digito && !vacio ? "max" : ""}" style="width:${(100 * p).toFixed(1)}%"></div></div><span class="pct">${fmt(100 * p, 0)} %</span>`).join("");
    if (vacio) $("dg-respuesta").innerHTML = modo === "segmentos" ? "Toca segmentos para formar un número…" : "Dibuja un número…";
    else {
      const seguro = orden[0][0];
      const duda = seguro < 0.6 ? ` <span class="chico" style="color:var(--texto-2)">(duda con el ${orden[1][1]})</span>` : "";
      $("dg-respuesta").innerHTML = `Creo que es un <b>${r.digito}</b> · ${fmt(100 * seguro, 0)} % segura${duda}` +
        (etiquetaFija !== null ? ` <span class="chico">${etiquetaFija === r.digito ? "✓" : "✗"} era un ${etiquetaFija}</span>` : "");
    }
    $("dg-cuentas").innerHTML = `Para decidir hizo 3 multiplicaciones de matrices, <b>${fmtEntero(Red.multiplicacionesPorPrediccion())}</b>
      multiplicaciones de números en total, en <b>${fmt(r.ms, 1)} milésimas de segundo</b> en este dispositivo. Los pesos son los que
      aprendió la red con nuestro programa en C++ (lee bien ${fmt(window.PESOS.exactitud_prueba, 0)} de cada 100 dígitos nuevos).`;
  }

  // ------------------------------------------------------------ controles
  function cambiarModo(m) {
    modo = m; imagenFija = null; etiquetaFija = null;
    $("modo-segmentos").setAttribute("aria-pressed", m === "segmentos");
    $("modo-dibujar").setAttribute("aria-pressed", m === "dibujar");
    $("segmentos").style.display = m === "segmentos" ? "block" : "none";
    lienzo.style.display = m === "dibujar" ? "block" : "none";
    $("dg-consejo").innerHTML = m === "segmentos"
      ? "Toca los segmentos para encenderlos, como en un reloj digital. Prueba también a dejar uno a medias: ¿qué dice la red?"
      : "La red aprendió con dígitos de reloj digital (trazos rectos). Dibuja grande y con líneas rectas, el 1 como una raya. Los números muy curvos le cuestan: nunca vio uno así.";
    pintarLienzo(); programar();
  }
  $("modo-segmentos").onclick = () => cambiarModo("segmentos");
  $("modo-dibujar").onclick = () => cambiarModo("dibujar");
  $("dg-borrar").onclick = () => {
    trazos = []; imagenFija = null; etiquetaFija = null;
    encendidos.fill(false); $("segmentos").querySelectorAll("polygon").forEach(p => p.classList.remove("on"));
    pintarLienzo(); programar();
  };
  $("dg-azar").onclick = () => {
    const d = Math.floor(Math.random() * 10);
    if (modo !== "dibujar") cambiarModo("dibujar");
    imagenFija = Red.digitoAlAzar(d); etiquetaFija = d; trazos = [];
    pintarLienzo(); programar();
  };
  $("dg-ruido").oninput = () => { $("dg-ruido-v").textContent = `${$("dg-ruido").value} %`; nuevoRuido(); programar(); };

  nuevoRuido();
  // Empieza con un 3 encendido para que se vea funcionando desde el principio.
  Red.SEGMENTOS[3].split("").forEach((s, i) => { encendidos[i] = s === "1"; });
  $("segmentos").querySelectorAll("polygon").forEach((p, i) => p.classList.toggle("on", encendidos[i]));
  cambiarModo("segmentos");
  Visor.registrar("dibuja", { mostrar() { pintarLienzo(); actualizar(); } });
})();
