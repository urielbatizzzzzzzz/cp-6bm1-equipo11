// multiplicar.js — Pestaña 1: qué es multiplicar matrices (4×4 que se toca) y por qué
// importa el orden (simulación del escritorio = caché y el almacén = RAM).
"use strict";
(function multiplicar() {
  // ================================================================ parte 1: 4×4
  const N = 4;
  let A, B, C, ocupado = false, temporizadores = [];
  const celdas = (id) => [...$(id).children];
  const azar = () => Array.from({ length: N }, () => Array.from({ length: N }, () => 1 + Math.floor(Math.random() * 5)));

  function construir() {
    A = azar(); B = azar(); C = Array.from({ length: N }, () => Array(N).fill(null));
    for (const [id, M] of [["mat-a", A], ["mat-b", B], ["mat-c", C]]) {
      const cont = $(id);
      cont.style.gridTemplateColumns = `repeat(${N}, auto)`;
      cont.innerHTML = M.flatMap((fila, i) => fila.map((v, j) => `<div data-i="${i}" data-j="${j}">${v ?? "?"}</div>`)).join("");
    }
    celdas("mat-c").forEach(c => c.addEventListener("click", () => { if (!ocupado) calcularCasilla(+c.dataset.i, +c.dataset.j, 420); }));
    $("cuenta").innerHTML = "Toca una casilla de <b>C</b>.";
    $("cuenta-ops").textContent = "";
  }
  function limpiar() {
    for (const id of ["mat-a", "mat-b", "mat-c"]) celdas(id).forEach(c => c.classList.remove("fila", "col", "ahora", "sel"));
  }
  const esperar = (ms) => new Promise(r => temporizadores.push(setTimeout(r, ms)));

  // Anima una casilla: fila i de A por columna j de B, término por término.
  async function calcularCasilla(i, j, pausa) {
    limpiar();
    const a = celdas("mat-a"), b = celdas("mat-b"), c = celdas("mat-c");
    for (let k = 0; k < N; k++) { a[i * N + k].classList.add("fila"); b[k * N + j].classList.add("col"); }
    c[i * N + j].classList.add("sel");
    let suma = 0;
    const terminos = [];
    for (let k = 0; k < N; k++) {
      a.forEach(x => x.classList.remove("ahora")); b.forEach(x => x.classList.remove("ahora"));
      a[i * N + k].classList.add("ahora"); b[k * N + j].classList.add("ahora");
      suma += A[i][k] * B[k][j];
      terminos.push(`<span class="a">${A[i][k]}</span>×<span class="b">${B[k][j]}</span>`);
      $("cuenta").innerHTML = `C[${i + 1},${j + 1}] = ${terminos.join(" + ")}${k === N - 1 ? ` = <b>${suma}</b>` : " + …"}`;
      await esperar(pausa);
    }
    C[i][j] = suma;
    c[i * N + j].textContent = suma; c[i * N + j].classList.add("lleno");
    a.forEach(x => x.classList.remove("ahora")); b.forEach(x => x.classList.remove("ahora"));
  }
  $("btn-calcular-todo").onclick = async () => {
    if (ocupado) return;
    ocupado = true; $("btn-calcular-todo").disabled = true;
    let hechas = 0;
    for (let i = 0; i < N; i++) for (let j = 0; j < N; j++) {
      await calcularCasilla(i, j, 70);
      hechas += N;
      $("cuenta-ops").textContent = `${hechas} de ${N * N * N} multiplicaciones`;
    }
    limpiar(); ocupado = false; $("btn-calcular-todo").disabled = false;
    $("cuenta").innerHTML = `Listo: ${N * N} casillas × ${N} multiplicaciones cada una = <b>${N * N * N} multiplicaciones</b> (y casi otras tantas sumas).`;
  };
  $("btn-otros").onclick = () => { temporizadores.forEach(clearTimeout); temporizadores = []; ocupado = false; $("btn-calcular-todo").disabled = false; construir(); };
  $("escala-ops").innerHTML = `Con tablas de 4×4 son 64 multiplicaciones. Con tablas de 1 000 × 1 000 son <b>mil millones</b>.
    Y si el tamaño se duplica, el trabajo no se duplica: <b>se multiplica por 8</b>. Una red neuronal hace esto miles de veces por segundo.`;
  construir();

  // ================================================================ parte 2: escritorio vs almacén
  const n = 8, HOJA = 4, ESCRITORIO = 8, T = 4;
  // Orden de las cuentas: cada paso es C[i][j] += A[i][k] · B[k][j].
  function ordenNormal() { const r = []; for (let i = 0; i < n; i++) for (let j = 0; j < n; j++) for (let k = 0; k < n; k++) r.push([i, j, k]); return r; }
  function ordenCajitas() {
    const r = [];
    for (let ii = 0; ii < n; ii += T) for (let jj = 0; jj < n; jj += T) for (let kk = 0; kk < n; kk += T)
      for (let i = ii; i < ii + T; i++) for (let j = jj; j < jj + T; j++) for (let k = kk; k < kk + T; k++) r.push([i, j, k]);
    return r;
  }
  function crearCorredor(orden, cv, cont) {
    return { orden, cv, cont, paso: 0, escritorio: [], viajes: 0, nuevas: [], terminos: new Int8Array(n * n) };
  }
  const hojaDe = (m, f, c) => `${m}${f}_${Math.floor(c / HOJA)}`;
  // Lee un número: si su hoja no está en el escritorio, viaje al almacén (y se devuelve la más vieja).
  function leer(r, id) {
    const i = r.escritorio.indexOf(id);
    if (i >= 0) r.escritorio.splice(i, 1);
    else { r.viajes++; r.nuevas.push(id); if (r.escritorio.length >= ESCRITORIO) r.escritorio.shift(); }
    r.escritorio.push(id);
  }
  function avanzar(r) {
    if (r.paso >= r.orden.length) return false;
    const [i, j, k] = r.orden[r.paso++];
    r.nuevas = [];
    leer(r, hojaDe("A", i, k));
    leer(r, hojaDe("B", k, j));
    r.terminos[i * n + j]++;
    return true;
  }
  function dibujar(r) {
    const ancho = r.cv.clientWidth;
    if (!ancho) return;
    const hueco = 10, celda = Math.floor((ancho - 2 * hueco) / (3 * n)), alto = celda * n + 20;
    const { ctx } = prepararCanvas(r.cv, alto);
    const actual = r.paso > 0 ? r.orden[r.paso - 1] : null;
    const enEscritorio = new Set(r.escritorio), nuevas = new Set(r.nuevas);
    const cVacio = css("--vacio"), cDesk = `color-mix(in srgb, ${css("--s3")} 45%, ${css("--superficie")})`;
    ctx.font = "12px system-ui"; ctx.textBaseline = "top"; ctx.fillStyle = css("--texto-2");
    const grids = [["A", 0], ["B", celda * n + hueco], ["C", 2 * (celda * n + hueco)]];
    for (const [nombre, x0] of grids) {
      ctx.fillStyle = css("--texto-2"); ctx.fillText(nombre, x0, 0);
      for (let f = 0; f < n; f++) for (let c = 0; c < n; c++) {
        const x = x0 + c * celda, y = 18 + f * celda;
        let color = cVacio;
        if (nombre !== "C") { if (enEscritorio.has(hojaDe(nombre, f, c))) color = cDesk; }
        else { const t = r.terminos[f * n + c] / n; color = t ? `color-mix(in srgb, ${css("--texto-2")} ${Math.round(25 + 60 * t)}%, ${css("--superficie")})` : cVacio; }
        ctx.fillStyle = color; ctx.fillRect(x + 1, y + 1, celda - 2, celda - 2);
        if (nombre !== "C" && nuevas.has(hojaDe(nombre, f, c))) { ctx.strokeStyle = css("--s2"); ctx.lineWidth = 2; ctx.strokeRect(x + 2, y + 2, celda - 4, celda - 4); }
      }
      if (actual) {
        const [i, j, k] = actual;
        const [f, c] = nombre === "A" ? [i, k] : nombre === "B" ? [k, j] : [i, j];
        ctx.fillStyle = nombre === "C" ? css("--texto") : css("--s1");
        if (nombre === "C") { ctx.strokeStyle = css("--texto"); ctx.lineWidth = 2; ctx.strokeRect(x0 + c * celda + 1, 18 + f * celda + 1, celda - 2, celda - 2); }
        else ctx.fillRect(x0 + c * celda + 1, 18 + f * celda + 1, celda - 2, celda - 2);
      }
    }
    const total = r.orden.length;
    r.cont.innerHTML = `<span>cuentas: <b>${r.paso}</b> / ${total}</span><span>viajes al almacén: <b style="color:var(--s2)">${r.viajes}</b></span>`;
  }

  let normal, cajitas, animando = false, ultimo = 0, acumulado = 0;
  function reiniciar() {
    normal = crearCorredor(ordenNormal(), $("cv-normal"), $("cont-normal"));
    cajitas = crearCorredor(ordenCajitas(), $("cv-cajitas"), $("cont-cajitas"));
    dibujar(normal); dibujar(cajitas);
  }
  function cuadro(ahora) {
    if (!animando) return;
    const dt = Math.min(100, ahora - ultimo); ultimo = ahora;
    const v = +$("vel-carrera").value / 100, pasosPorSeg = 1 + v * v * 300;
    acumulado += dt / 1000 * pasosPorSeg;
    let siguen = true;
    while (acumulado >= 1) { acumulado--; siguen = avanzar(normal) | avanzar(cajitas); if (!siguen) break; }
    dibujar(normal); dibujar(cajitas);
    if (siguen) requestAnimationFrame(cuadro); else terminar();
  }
  function terminar() {
    animando = false;
    $("btn-carrera").textContent = "↺ Otra vez";
    if (normal.paso >= normal.orden.length) {
      cajitas.cont.insertAdjacentHTML("beforeend", `<span>➜ <b>${veces(normal.viajes / cajitas.viajes)}</b> menos viajes</span>`);
    }
  }
  $("btn-carrera").onclick = () => {
    if (animando) { animando = false; $("btn-carrera").textContent = "▶ Seguir"; return; }
    if (normal.paso >= normal.orden.length) reiniciar();
    animando = true; ultimo = performance.now(); acumulado = 0;
    $("btn-carrera").textContent = "⏸ Pausa";
    requestAnimationFrame(cuadro);
  };
  $("btn-carrera-paso").onclick = () => {
    if (animando) { animando = false; $("btn-carrera").textContent = "▶ Seguir"; }
    if (normal.paso >= normal.orden.length) reiniciar();
    avanzar(normal); avanzar(cajitas); dibujar(normal); dibujar(cajitas);
    if (normal.paso >= normal.orden.length) terminar();
  };

  Visor.registrar("multiplicar", {
    mostrar() { if (!normal) reiniciar(); else { dibujar(normal); dibujar(cajitas); } },
    ocultar() { if (animando) { animando = false; $("btn-carrera").textContent = "▶ Seguir"; } },
  });
})();
