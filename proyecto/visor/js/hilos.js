// hilos.js — Pestaña 2: reproduce la traza que grabó el programa en C++ (qué hilo
// calculó cada bloque y cuándo). En vivo, en_vivo.js le pasa una traza recién grabada.
"use strict";
const Hilos = (() => {
  let T = null, base = null, comparada = null, lado = 0;
  let animando = false, t0 = null, tReal = Infinity, escalaLenta = 1;
  const DURACION_MS = 7000;  // lo que dura en pantalla la corrida de 1 hilo

  function cargar(traza, origen) {
    T = traza; lado = T.bloques_por_lado;
    base = T.corridas[0];
    comparada = T.corridas[T.corridas.length - 1];
    escalaLenta = DURACION_MS / base.tiempo_ms;
    const sel = $("sel-corrida");
    sel.innerHTML = T.corridas.slice(1).map((c, i) => `<option value="${i + 1}">${c.hilos} hilos</option>`).join("");
    sel.value = String(T.corridas.length - 1);
    $("sel-corrida").closest("label").style.display = T.corridas.length > 2 ? "" : "none";
    $("hilos-explica").innerHTML = `La tabla resultado de una multiplicación de ${T.n}×${T.n}, partida en ${lado * lado}
      <span class="t" data-t="bloque">bloques</span> de ${T.bloque}×${T.bloque}. Cada cuadrito se pinta del color del
      <span class="t" data-t="hilo">hilo</span> («empleado») que lo calculó, en el momento en que lo hizo. A la izquierda
      trabaja uno solo; a la derecha, varios a la vez. ${origen ? "" : "Lo grabó el programa real y aquí se ve en cámara lenta."}`;
    Visor.prepararTerminos?.($("hilos-explica"));
    const aviso = $("hilos-vivo");
    aviso.style.display = origen ? "block" : "none";
    if (origen) aviso.innerHTML = origen;
    animando = false; tReal = Infinity;
    $("btn-hilos").textContent = "▶ Reproducir";
    if (Visor.activo === "hilos") pintar();
  }

  function pintar() {
    if (!T) return;
    const total = lado * lado;
    const ha = dibujarBloques($("cv-a"), lado, base.eventos, tReal);
    const hb = dibujarBloques($("cv-b"), lado, comparada.eventos, tReal);
    $("rot-a").textContent = "1 hilo";
    $("rot-b").textContent = `${comparada.hilos} hilos`;
    $("t-a").textContent = ha === total ? `listo en ${fmtTiempo(base.tiempo_ms)}` : `${ha} de ${total} bloques`;
    $("t-b").textContent = hb === total ? `listo en ${fmtTiempo(comparada.tiempo_ms)} · ${veces(base.tiempo_ms / comparada.tiempo_ms)} más rápido` : `${hb} de ${total} bloques`;
    $("reloj-hilos").textContent = isFinite(tReal) ? `tiempo real: ${fmtTiempo(tReal)} · cámara lenta: ${fmtEntero(escalaLenta)} veces` : "";
    dibujarGantt($("cv-gantt"), comparada.eventos, comparada.hilos, base.tiempo_ms, tReal);
    $("gantt-nota").textContent = `(${comparada.hilos} hilos, en la misma escala de tiempo que el de 1 hilo)`;
    leyendaHilos($("leyenda-hilos"), Math.max(...T.corridas.map(c => c.hilos)));
  }
  function cuadro(ahora) {
    if (!animando) return;
    if (t0 === null) t0 = ahora;
    tReal = (ahora - t0) / escalaLenta;
    pintar();
    if (tReal < base.tiempo_ms) requestAnimationFrame(cuadro);
    else { animando = false; tReal = Infinity; pintar(); $("btn-hilos").textContent = "▶ Reproducir"; }
  }
  $("btn-hilos").onclick = () => {
    if (!T) return;
    if (animando) { animando = false; tReal = Infinity; pintar(); $("btn-hilos").textContent = "▶ Reproducir"; return; }
    animando = true; t0 = null; $("btn-hilos").textContent = "■ Detener"; requestAnimationFrame(cuadro);
  };
  $("sel-corrida").onchange = () => { comparada = T.corridas[Number($("sel-corrida").value)]; if (!animando) pintar(); };

  if (D) cargar(D.traza, null);
  Visor.registrar("hilos", {
    mostrar() { pintar(); },
    ocultar() { if (animando) { animando = false; tReal = Infinity; $("btn-hilos").textContent = "▶ Reproducir"; } },
  });
  return { cargar };
})();
