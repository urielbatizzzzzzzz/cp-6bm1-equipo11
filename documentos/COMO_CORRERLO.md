# Cómo correr el proyecto y el visor

**La multiplicación de matrices como núcleo del Deep Learning** — Equipo 11, Cómputo Paralelo, ESCOM-IPN

Este documento explica cómo compilar y correr el proyecto, cómo abrir el visor (la página interactiva) y
cómo usarlo en la exposición. Al final vienen las capturas, cada una con un párrafo de contexto listo para
el reporte.

---

## 1. Qué hay en el proyecto

| Pieza | Qué hace |
|---|---|
| `proyecto/include/matriz/` | La librería en C++: multiplica matrices con OpenMP (varios hilos) y por bloques de 64×64 (caché). |
| `./build/red_neuronal` | Entrena una red neuronal de dígitos usando sólo la librería y muestra en qué se va el tiempo. |
| `./build/demo`, `./build/benchmark` | Verificación, comparación contra el método normal y barrido de tamaños × hilos (CSV). |
| `./build/visor` | Corre todas las mediciones y escribe `visor/datos.js` y `visor/pesos.js` para el visor. |
| `./build/en_vivo` | Servidor web pequeño: sirve el visor y corre la librería **en el momento** en que el visor lo pide. |
| `proyecto/visor/index.html` | El visor: 10 pestañas interactivas, funciona en computadora y celular, sin internet. |

## 2. Requisitos

- Linux o **WSL2** (Ubuntu) con `g++` (ya trae OpenMP) y CMake ≥ 3.16.
  - Sin CMake y sin `sudo`: `python3 -m venv ~/cp-env && source ~/cp-env/bin/activate && pip install cmake`.
  - Si CMake dice que no encuentra OpenMP: `sudo apt install build-essential`.
- Un navegador moderno (Chrome, Edge, Firefox o Safari), en computadora o celular.

## 3. Compilar y probar

Desde la carpeta `proyecto/`:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build        # 78 verificaciones de que los resultados son correctos
```

Compila sin advertencias. Si se compila dentro de `/mnt/c/...` en WSL, `make` muestra avisos de *Clock skew
detected*: vienen de los relojes de Windows y Linux, no del código, y se pueden ignorar.

## 4. Abrir el visor

**En línea, sin instalar nada:** https://urielbatizzzzzzzz.github.io/cp-6bm1-equipo11/ (se abre igual en
el celular). Se actualiza solo cada vez que cambia `proyecto/visor/` en main. Es como el doble clic:
funciona todo menos la pestaña **9. En vivo**, salvo que `./build/en_vivo` esté corriendo en esa misma
computadora.

En la laptop hay dos formas. La segunda es la que hay que usar en la exposición.

### 4.1 Con doble clic (sin nada corriendo)

Abrir `proyecto/visor/index.html` en el navegador. Funciona todo menos la pestaña **9. En vivo**: las
mediciones de la laptop ya vienen guardadas en `visor/datos.js`, y «Pruébalo tú», «Dibuja un dígito» y
«Videojuegos 3D» calculan en el propio navegador.

### 4.2 Modo en vivo (recomendado para presentar)

```bash
./build/en_vivo                 # en la laptop, desde proyecto/
```

y abrir **http://localhost:8077**. Además de todo lo anterior, en la pestaña **9. En vivo**:

- **Núcleos en tiempo real:** la laptop multiplica sin parar y se ve el uso de cada núcleo y los GFLOPS
  de cada vuelta. Con 4 hilos se llenan 4 barras; con 16, todas.
- **Entrenar la red en vivo:** la red se entrena desde cero y la gráfica crece con cada paso.
- **Grabar qué hace cada hilo:** graba una multiplicación nueva y la reproduce en «2. Hilos trabajando».

`Ctrl+C` lo apaga. Si el puerto 8077 está ocupado: `./build/en_vivo 9000` y abrir `http://localhost:9000`.

### 4.3 Desde un celular (opcional)

El celular debe estar en la **misma red wifi** que la laptop. Como el programa corre dentro de WSL2, Windows
tiene que dejar pasar la conexión. Una de estas dos (sólo se hace una vez; necesita permisos de
administrador):

- **Opción A (Windows 11 22H2 o más nuevo):** crear `C:\Users\<usuario>\.wslconfig` con

  ```ini
  [wsl2]
  networkingMode=mirrored
  ```

  y correr `wsl --shutdown` en PowerShell.
- **Opción B:** en PowerShell como administrador, con la IP de WSL (`wsl hostname -I`, la primera):

  ```powershell
  netsh interface portproxy add v4tov4 listenport=8077 listenaddress=0.0.0.0 connectport=8077 connectaddress=<IP de WSL>
  ```

En ambos casos hay que permitir el puerto 8077 en el Firewall de Windows (red privada). La IP de la laptop
sale con `ipconfig` (Adaptador de LAN inalámbrica Wi-Fi → Dirección IPv4). En el celular se abre
`http://<IP de la laptop>:8077`.

Si no se puede configurar la red, «Pruébalo tú», «Dibuja un dígito» y «Videojuegos 3D» funcionan igual en
el celular abriendo una copia de la carpeta `visor/`.

## 5. Volver a medir

```bash
./build/visor                   # ~1-2 min; reescribe visor/datos.js y visor/pesos.js
```

**Antes de la entrega conviene medir con la laptop conectada a la corriente y en modo de máximo
rendimiento:** en batería el procesador baja su velocidad (las mediciones actuales se tomaron en
batería, y así lo indica el visor). Si se vuelve a medir, hay que actualizar también los números de la
propuesta (Cuadro 1, Figura 1 y secciones 5.1 a 5.3) y volver a tomar las capturas.

## 6. Cómo recorrerlo en la exposición

1. Abrir `http://localhost:8077` y pulsar **Modo presentación** (arriba a la derecha): agranda la letra y
   muestra abajo qué decir en cada pestaña. Se avanza con las flechas ← → del teclado.
2. Orden sugerido: Inicio → 1 (tocar una casilla y correr «El escritorio y el almacén») → 2 (Reproducir)
   → 3 (1 empleado, luego 8, luego «Comparar con el método normal») → 4 → 5 → 6 (que alguien del público
   dibuje un número) → 7 (girar la dona) → 8 → 9 (1 hilo y luego 16; entrenar en vivo) → 10.
3. Las palabras subrayadas con puntos tienen una explicación corta: tocarlas si alguien pregunta.

## 7. Si algo falla

| Problema | Qué hacer |
|---|---|
| El visor dice «Faltan los datos medidos» | Correr `./build/visor` desde `proyecto/`. |
| «En vivo» dice «No encuentro el programa en vivo» | Correr `./build/en_vivo` y pulsar **Reintentar**. Mejor abrir la página desde `http://localhost:8077`. |
| «La laptop está ocupada» | Otro cálculo en vivo está corriendo (sólo se permite uno a la vez). Esperar unos segundos. |
| `No se pudo abrir el puerto` | El puerto está ocupado: usar otro, `./build/en_vivo 9000`. |
| La red no reconoce un dibujo | Aprendió con dígitos de reloj digital: dibujar grande y con trazos rectos, el 1 como una raya. |

---

## 8. Capturas para el reporte

Las imágenes están en [`capturas/`](capturas/). Se tomaron el 7 de diciembre de 2026 en la laptop del
integrante 1 (AMD Ryzen AI 7 350, 8 núcleos / 16 hilos, funcionando con batería). Los números del visor son
los de `visor/datos.js`, los mismos de la propuesta; las capturas 5, 9, 11 y 12 muestran cálculos hechos en el
momento de tomarlas.

### Figura 1. Inicio del visor

![Inicio](capturas/01_inicio.jpg)

La página de inicio resume los resultados medidos: nuestro programa multiplica matrices de 1024×1024
**494 veces más rápido** que el método normal (de 9.2 segundos a 19 milésimas), el **99.7 %** de las
operaciones de la red neuronal son multiplicaciones de matrices, la red lee bien **91 de cada 100** dígitos
que nunca vio, y entrena **143 veces más rápido**. Desde aquí se llega a las diez pestañas del recorrido.

### Figura 2. Qué es multiplicar matrices

![Multiplicar una casilla](capturas/02_multiplicar_casilla.jpg)

Al tocar una casilla del resultado C se iluminan la fila de A y la columna de B que la forman, y aparece la
cuenta: cada casilla es una fila por una columna, multiplicando número por número y sumando. Con tablas de
4×4 son 64 multiplicaciones; con tablas de 1 000 × 1 000, mil millones. Al duplicar el tamaño, el trabajo
se multiplica por ocho.

### Figura 3. El escritorio y el almacén (memoria caché)

![Escritorio y almacén](capturas/03_escritorio_y_almacen.jpg)

Simulación de la segunda idea del proyecto. Las dos computadoras hacen exactamente las mismas cuentas;
sólo cambia el orden. El escritorio (caché) guarda 8 hojas de 4 números. El método normal recorre B por
columnas y tiene que ir al almacén (RAM) una y otra vez (309 viajes a la mitad de la carrera, 528 al
final). Por cajitas de 4×4 aprovecha cada hoja antes de devolverla: 64 viajes en total, unas **8 veces
menos**.

### Figura 4. Los hilos trabajando

![Hilos trabajando](capturas/04_hilos_trabajando.jpg)

Traza real grabada por el programa: cada cuadro es un bloque de 64×64 del resultado de una multiplicación
de 1024×1024, pintado del color del hilo que lo calculó. Se reproduce en cámara lenta (40 veces) y con la
misma escala de tiempo para los dos lados. Cuando un solo hilo lleva 94 de 256 bloques, los 16 hilos ya
terminaron: 173 ms contra 24.6 ms, **7 veces más rápido**. Cada bloque lo calcula un solo hilo, así que no
hay condiciones de carrera.

### Figura 5. Pruébalo tú (en el navegador, en tiempo real)

![Pruébalo tú](capturas/05_pruebalo_tu.jpg)

El mismo método, programado en JavaScript con Web Workers, corriendo en el dispositivo de quien ve la
página: cada «empleado» toma el siguiente bloque libre, como `schedule(dynamic)` de OpenMP. En la captura,
para 1024×1024: el método normal tardó 8.96 s, un empleado 2.55 s y ocho empleados 0.46 s (**5.5 veces**
más rápido que uno y **19 veces** más que el método normal). A la derecha se ve qué bloques hizo cada
empleado y cuándo. Estos tiempos son del navegador, no del programa en C++.

### Figura 6. ¿Cuánto más rápido?

![Cuánto más rápido](capturas/06_cuanto_mas_rapido.jpg)

Izquierda: tiempo de una multiplicación con el método normal y con nuestro programa (escala logarítmica):
185, 161 y 494 veces más rápido para 256, 512 y 1024. Derecha: aceleración según el número de hilos
contra la ideal (línea punteada). Con 8 hilos se logra ~5.1 veces (64 % de lo ideal) y con 16, ~7.5 veces:
los hilos 9 a 16 comparten los 8 núcleos físicos. Con matrices de 256 hay pocos bloques y repartirlos
cuesta casi tanto como calcularlos.

### Figura 7. La red neuronal aprende

![La red aprende](capturas/07_red_aprende.jpg)

Entrenamiento de una red 784-512-256-10 (535 818 pesos) con nuestro programa. La pérdida baja en los 400
pasos y la exactitud en imágenes nunca vistas sube de 9 % (azar) a **91 %**. Del tiempo de cada ronda
(350 milésimas), el 71 % es multiplicar matrices; aunque son el 99.7 % de las cuentas, lo demás pesa más
de lo que parece porque mueve muchos datos (ley de Amdahl). Abajo, ejemplos de prueba con la predicción
de la red.

### Figura 8. Dibuja un dígito

![Dibuja un dígito](capturas/08_dibuja_un_digito.jpg)

La red entrenada con nuestro programa funcionando en el navegador: se dibuja un número con el dedo o el
mouse y la red lo lee al instante con **3 multiplicaciones de matrices** (535 040 multiplicaciones de
números en un milisegundo). Se ve lo que «ve» cada capa y la probabilidad de cada dígito. Los pesos se
exportan desde C++ en 8 bits, sin perder exactitud (90 % contra 90.9 % original).

### Figura 9. Caso práctico: videojuegos y gráficos 3D

![Videojuegos 3D](capturas/09_videojuegos_3d.jpg)

Una dona de 4 000 puntos que se gira con el dedo. En cada cuadro, la posición de todos los puntos sale de
una sola multiplicación V(4000×4)·R(4×4), igual que en la tarjeta gráfica de un videojuego. En la laptop,
con nuestro programa en C++ y 16 hilos, se transforman 53 millones de puntos por segundo: suficiente para
mover casi un millón de puntos en cada cuadro a 60 cuadros por segundo.

### Figura 10. Tarjeta gráfica NVIDIA T4 simulada

![Tarjeta gráfica simulada](capturas/10_tarjeta_grafica_simulada.jpg)

Como nadie del equipo tiene una GPU NVIDIA, el programa ejecuta el algoritmo de la tarjeta en la CPU (el
resultado es real) y estima el tiempo de una T4 con un modelo de rendimiento. Las barras con rayas son
**estimaciones**: la ventaja va de ~3 veces con matrices chicas (copiar los datos por PCIe cuesta casi lo
mismo que calcular) a ~11 veces con matrices de 4096×4096.

### Figura 11. En vivo: los núcleos de la laptop

![Núcleos en vivo](capturas/11_en_vivo_nucleos.jpg)

Con `./build/en_vivo` corriendo, el visor le pide a la laptop que multiplique matrices de 1024×1024 sin
parar durante 6 segundos y recibe al instante el uso de cada núcleo y los GFLOPS de cada vuelta. Con 16
hilos los 16 núcleos están al 100 % y se alcanzan ~99 GFLOPS; con 1 hilo, 12 GFLOPS y una sola barra
llena.

### Figura 12. En vivo: entrenar la red

![Entrenamiento en vivo](capturas/12_en_vivo_entrenamiento.jpg)

La laptop entrena la red desde cero mientras la gráfica crece paso a paso. En la captura va en el paso 154
de 400: cada paso tarda ~16 ms, el 61 % multiplicando matrices, y la red ya acierta 80 de cada 100 dígitos
nuevos. Los 16 núcleos trabajan al 100 %.

### Figura 13. Vista en celular

![Celular](capturas/13_vista_celular.jpg)

El visor se adapta a pantallas chicas: las pestañas se deslizan de lado, las tarjetas se apilan y todos
los controles se usan con el dedo (tocar casillas, dibujar, girar la dona).

### Figura 14. Modo presentación

![Modo presentación](capturas/14_modo_presentacion.jpg)

Para la exposición: letra más grande y una barra abajo con el paso actual y qué decir en cada pestaña. Se
avanza con las flechas del teclado.
