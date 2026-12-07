// guia.js — Pestañas, glosario (palabras subrayadas), página de inicio y modo presentación.
"use strict";
(function guia() {
  const paneles = [...document.querySelectorAll("section.panel")];

  // ------------------------------------------------------------ guion de cada pestaña
  // Lo que conviene decir en una exposición; aparece abajo en modo presentación.
  const GUION = {
    inicio: "Casi toda la IA es multiplicar matrices. Hicimos un programa en C++ que lo hace cientos de veces más rápido, y estos son los resultados medidos.",
    multiplicar: "Toquen una casilla de C: es una fila por una columna. Luego «Empezar»: mismas cuentas, distinto orden, y el método por cajitas va muchas menos veces al almacén. Esa es la idea 2.",
    hilos: "Idea 1: repartir el trabajo. A la izquierda un solo hilo; a la derecha 16 a la vez. Cada color es un hilo y nadie toca el bloque de otro.",
    pruebalo: "Ahora lo hace este dispositivo, en vivo. Primero con 1 empleado, luego con varios, y comparamos contra el método normal.",
    rapidez: "Juntando las dos ideas: cientos de veces más rápido que el método normal. Con más hilos mejora, pero no llega al ideal: los hilos 9 a 16 comparten núcleo.",
    red: "La prueba real: entrenar una red neuronal. Pasa de adivinar al azar a acertar 9 de cada 10, y casi todas sus operaciones son multiplicar matrices.",
    dibuja: "Que alguien del público dibuje un número. La red lo lee con 3 multiplicaciones de matrices, en milésimas de segundo.",
    tresd: "Otro caso práctico: un videojuego. Girar una figura es multiplicar todos sus puntos por una matriz de giro, en cada cuadro.",
    gpu: "Con una tarjeta gráfica sería todavía más rápido. Como no tenemos una, la simulamos: son estimaciones, no mediciones.",
    envivo: "Y esto es en vivo: la laptop trabajando ahora. Con 1 hilo se llena una barra; con 16 se llenan todas.",
    usos: "Para cerrar: esta misma operación está en traductores, recomendaciones, finanzas e ingeniería.",
  };

  // ------------------------------------------------------------ pestañas
  const barra = $("pestanas");
  barra.innerHTML = paneles.map((p, i) => `<a href="#${p.id}" data-tab="${p.id}">${i ? `${i}. ` : ""}${p.dataset.titulo}</a>`).join("");
  function mostrar(id, desplazar = true) {
    if (!paneles.some(p => p.id === id)) id = "inicio";
    const anterior = Visor.activo;
    if (anterior && anterior !== id && Visor.paneles[anterior]?.ocultar) Visor.paneles[anterior].ocultar();
    for (const p of paneles) p.classList.toggle("visible", p.id === id);
    for (const a of barra.querySelectorAll("a")) {
      if (a.dataset.tab === id) {
        a.setAttribute("aria-current", "page");
        barra.scrollTo({ left: a.offsetLeft - barra.offsetLeft - (barra.clientWidth - a.clientWidth) / 2, behavior: "smooth" });  // sólo la barra, no la página
      }
      else a.removeAttribute("aria-current");
    }
    Visor.activo = id;
    ocultarTip(); ocultarGlosa();
    if (desplazar) scrollTo({ top: 0 });
    Visor.paneles[id]?.mostrar?.(false);
    actualizarPresentacion();
  }
  Visor.mostrarPestana = (id) => { if (location.hash !== "#" + id) location.hash = id; else mostrar(id); };
  addEventListener("hashchange", () => mostrar(location.hash.slice(1)));
  let esperaResize = null;
  addEventListener("resize", () => { clearTimeout(esperaResize); esperaResize = setTimeout(() => Visor.redibujar(), 120); });

  // ------------------------------------------------------------ glosario
  const GLOSARIO = {
    subrayado: ["Así", "Estas palabras tienen una explicación corta. Tócalas o pasa el mouse encima."],
    matriz: ["Matriz", "Una tabla de números, como una hoja de Excel: filas y columnas, con un número en cada casilla."],
    multiplicar: ["Multiplicar matrices", "Cada casilla del resultado sale de tomar una fila de la primera tabla y una columna de la segunda, multiplicar número por número y sumar todo."],
    hilo: ["Hilo", "Un «empleado» de la computadora: una lista de tareas que se ejecuta por su cuenta. La laptop de las pruebas puede tener 16 trabajando a la vez."],
    nucleo: ["Núcleo", "Un «cerebro» del procesador que trabaja por su cuenta. La laptop tiene 8 núcleos, y cada uno atiende 2 hilos (16 en total)."],
    bloque: ["Bloque", "Un pedazo de 64×64 casillas de la tabla resultado. Se reparten bloques entre los hilos, y cada bloque es del tamaño justo para caber en la memoria rápida."],
    cache: ["Escritorio (memoria caché)", "Memoria pequeña y muy rápida, pegada al procesador. Sólo caben unos pocos datos."],
    ram: ["Almacén (memoria RAM)", "Memoria grande pero mucho más lenta. Ir por un dato a la RAM tarda decenas de veces más que tomarlo del escritorio."],
    speedup: ["Veces más rápido", "Tiempo con 1 hilo ÷ tiempo con varios hilos. Si con 1 tarda 8 s y con 8 hilos tarda 1 s, es 8 veces más rápido."],
    gflops: ["GFLOPS", "Miles de millones de operaciones (multiplicaciones o sumas) por segundo. Mide qué tan rápido calcula."],
    epoca: ["Ronda (época)", "Una vuelta completa de práctica: la red ve una vez cada imagen de entrenamiento."],
    perdida: ["Pérdida", "Qué tan equivocada está la red. Empieza alta y baja conforme aprende."],
    pesos: ["Pesos", "Los números que la red ajusta al aprender. Están guardados en matrices: aprender es cambiarlos poco a poco."],
    red: ["Red neuronal", "Un programa que aprende de ejemplos. Está hecho de capas, y cada capa es una multiplicación de matrices."],
    gpu: ["Tarjeta gráfica (GPU)", "Un procesador con miles de núcleos pequeños. Nació para videojuegos y es ideal para multiplicar matrices."],
    pcie: ["PCIe", "El «cable» por el que viajan los datos entre la computadora y la tarjeta gráfica. Copiar por ahí también toma tiempo."],
    vertice: ["Vértice", "Un punto de una figura 3D. Mover la figura es calcular la nueva posición de todos sus puntos."],
    worker: ["Web Worker", "Un hilo del navegador: corre en paralelo con la página. Tu dispositivo puede tener varios trabajando a la vez."],
    amdahl: ["Ley de Amdahl", "Lo que no aceleras termina marcando el límite: si una parte ya es rapidísima, el tiempo que queda es el de las demás."],
  };
  const glosa = $("glosa");
  let glosaDe = null;
  function ocultarGlosa() { glosa.style.display = "none"; glosaDe = null; }
  function mostrarGlosa(t) {
    const def = GLOSARIO[t.dataset.t];
    if (!def) return;
    glosa.innerHTML = `<b>${def[0]}</b>${def[1]}`;
    glosa.style.display = "block";
    const r = t.getBoundingClientRect();
    const x = Math.max(12, Math.min(r.left, innerWidth - glosa.offsetWidth - 12));
    const y = r.bottom + 8 + glosa.offsetHeight > innerHeight ? r.top - glosa.offsetHeight - 8 : r.bottom + 8;
    glosa.style.left = x + "px"; glosa.style.top = y + "px";
    glosaDe = t;
  }
  function prepararTerminos(raiz = document) {
    for (const t of raiz.querySelectorAll(".t:not([tabindex])")) {
      t.tabIndex = 0; t.setAttribute("role", "button");
      t.addEventListener("pointerenter", (e) => { if (e.pointerType === "mouse") mostrarGlosa(t); });
      t.addEventListener("pointerleave", (e) => { if (e.pointerType === "mouse") ocultarGlosa(); });
      t.addEventListener("click", (e) => { e.stopPropagation(); glosaDe === t ? ocultarGlosa() : mostrarGlosa(t); });
      t.addEventListener("keydown", (e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); mostrarGlosa(t); } });
    }
  }
  Visor.prepararTerminos = prepararTerminos;
  document.addEventListener("click", (e) => { if (!e.target.closest(".t")) ocultarGlosa(); });
  addEventListener("scroll", ocultarGlosa, { passive: true });

  // ------------------------------------------------------------ inicio
  const DESCRIPCION = {
    multiplicar: "Toca casillas y mira la cuenta; luego, por qué el orden importa.",
    hilos: "La tabla resultado llenándose con 1 hilo contra 16.",
    pruebalo: "Tu dispositivo multiplica en paralelo, en tiempo real.",
    rapidez: "Gráficas: cuántas veces más rápido.",
    red: "Una red neuronal entrenada con nuestro programa.",
    dibuja: "Dibuja un número y la red lo adivina.",
    tresd: "Una dona 3D que gira con una multiplicación.",
    gpu: "Cuánto ganaría una tarjeta gráfica (simulada).",
    envivo: "La laptop trabajando en este momento.",
    usos: "Dónde se usa esto en la vida real.",
  };
  $("guia").innerHTML = paneles.slice(1).map((p, i) =>
    `<a href="#${p.id}"><div class="tarjeta"><span class="num">${i + 1}</span> <b>${p.dataset.titulo}</b><p>${DESCRIPCION[p.id] || ""}</p></div></a>`).join("");
  if (D) {
    const m = D.maquina;
    $("maquina").textContent = `Medido el ${m.fecha} en una laptop con ${m.cpu} (${m.hilos} hilos), ${m.corriente ?? "—"}. ` +
      `Todo es medición real, salvo lo marcado como SIMULADO.` + (m.corriente === "en batería" ? " En batería el procesador va más lento: conectada sale aún mejor." : "");
    const n1024 = D.ingenuo_vs_cpu[D.ingenuo_vs_cpu.length - 1];
    const des = D.red.desglose;
    const fracOps = des.flops_multiplicar_paso / (des.flops_multiplicar_paso + des.flops_resto_paso);
    const kpis = [
      [veces(n1024.ingenuo_s / n1024.cpu_s), `más rápido que el método normal (tablas de ${n1024.n}×${n1024.n}): de ${tiempoEnPalabras(n1024.ingenuo_s * 1000)} a ${tiempoEnPalabras(n1024.cpu_s * 1000)}`],
      [`${fmt(100 * fracOps, 1)} %`, "de las cuentas que hace la red neuronal al aprender son multiplicaciones de matrices"],
      [`${fmt(D.red.exactitud_final, 0)} de 100`, "dígitos que la red lee bien en imágenes que nunca había visto"],
      [veces(des.epoca_ingenua_estimada_s / des.epoca_s), `más rápido entrena la red: ${tiempoEnPalabras(des.epoca_s * 1000)} por ronda en vez de ${tiempoEnPalabras(des.epoca_ingenua_estimada_s * 1000)}`],
    ];
    $("kpis").innerHTML = kpis.map(([v, e]) => `<div class="tarjeta kpi"><div class="valor">${v}</div><div class="etiqueta">${e}</div></div>`).join("");
  } else {
    $("sin-datos").style.display = "block";
    $("kpis").style.display = "none";
  }

  // ------------------------------------------------------------ modo presentación
  const ids = paneles.map(p => p.id);
  function actualizarPresentacion() {
    const i = ids.indexOf(Visor.activo);
    $("pres-paso").textContent = `Paso ${i + 1} de ${ids.length} · ${paneles[i]?.dataset.titulo ?? ""}`;
    $("pres-texto").textContent = GUION[Visor.activo] || "";
    $("pres-ant").disabled = i <= 0; $("pres-sig").disabled = i >= ids.length - 1;
  }
  const mover = (d) => { const i = ids.indexOf(Visor.activo) + d; if (i >= 0 && i < ids.length) Visor.mostrarPestana(ids[i]); };
  function alternarPresentacion(activar) {
    document.body.classList.toggle("presentacion", activar);
    $("btn-presentacion").textContent = activar ? "✕ Salir de presentación" : "▶ Modo presentación";
    setTimeout(() => Visor.redibujar(), 50);
  }
  $("btn-presentacion").onclick = () => alternarPresentacion(!document.body.classList.contains("presentacion"));
  $("pres-salir").onclick = () => alternarPresentacion(false);
  $("pres-ant").onclick = () => mover(-1);
  $("pres-sig").onclick = () => mover(1);
  addEventListener("keydown", (e) => {
    if (!document.body.classList.contains("presentacion") || e.target.closest("input, select, textarea")) return;
    if (e.key === "ArrowRight" || e.key === "PageDown") { e.preventDefault(); mover(1); }
    if (e.key === "ArrowLeft" || e.key === "PageUp") { e.preventDefault(); mover(-1); }
    if (e.key === "Escape") alternarPresentacion(false);
  });

  prepararTerminos();
  if ("scrollRestoration" in history) history.scrollRestoration = "manual";
  mostrar(location.hash.slice(1) || "inicio", true);
  addEventListener("load", () => scrollTo({ top: 0 }));  // el navegador salta a la sección del #; se regresa arriba
})();
