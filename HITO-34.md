# Hito 34 — Sombras sobre objetos y tinte de actores, Android 0.34.0

La 0.34.0 está implementada en fuentes, compilada para PC y Android e instalada en el Samsung SM-S731B. La prueba física LAN pasó en ciudad, combate y orilla; se revisaron las tres capturas correspondientes. Una prueba posterior junto a una muralla confirmó también, mediante contratos y revisión visual, la recepción de una silueta dinámica sobre una pared.

## Recepción en edificios y objetos

Los edificios, muros, rocas y demás objetos estáticos reciben ahora la misma sombra animada que ya proyectaban el personaje, el arma y los NPC/enemigos. El shader calcula la posición mundial de cada vértice y utiliza la matriz de textura compartida de la cámara de luz.

PC aplica esta recepción en un segundo pase con niebla blanca y mezcla multiplicativa. Android obtiene el mismo resultado dentro del pase ordinario: modula el material antes de aplicar la niebla y atenúa la sombra según la visibilidad de ésta. No se añade otro render target, otra textura de sombra ni un pase adicional de escena.

La textura dinámica usa la unidad GLES 1, separada del material en la unidad 0. Textura, sampler y unidad activa se restauran al terminar. Los objetos opacos y transparentes conservan sus recorridos existentes. El diagnóstico `dynamic_shadow_object_draws` permite contrastar los draw calls receptores con `objects_draws`.

## Tinte original de actores bajo sombra

Se incorporan los `shadowmap.raw` originales de las tres ciudades: 60 celdas RGB565 de 256 × 256, con 131072 bytes por celda. El APK contiene 61 archivos —incluido el manifiesto— y 7.864.320 bytes de datos RAW, sin modificar los recursos originales.

El lector C++ compartido reproduce `CTerrainImpl::GetShadowMapColor`: convierte las coordenadas al texel correspondiente y conserva la composición nativa `(g,g,r)`. El color normalizado se aplica al material del protagonista, su arma equipada y los NPC/enemigos compatibles. El blanco fuera de una celda disponible deja el material sin cambios.

Android mantiene únicamente la ventana actual de terreno, normalmente de 6 a 9 celdas. Reutiliza las celdas presentes y carga/retira datos al cruzar; el máximo de esa ventana es 1.179.648 bytes (1,125 MiB). La carga inicial, el cambio de celda y la recreación del contexto sincronizan estos datos. Salir del mundo y cerrar los recursos libera el estado.

Los diagnósticos nuevos son `actor_shadow_ready`, `actor_shadow_manifest`, `actor_shadow_map`, `actor_shadow_cells`, `actor_shadow_cpu_bytes`, `actor_shadow_tinted_draws` y `actor_shadow_local_tint`. El script de prueba física de sombras también comprueba manifiesto, mapa, tamaño de ventana y orden de canales del tinte local. Un contador de tintes no blancos no equivale por sí solo a una validación visual.

## Verificación observada

- 66 contratos CTest aprobados, incluidos el contrato sintético RGB565 y las 60 celdas originales.
- 325 pruebas Python aprobadas mediante descubrimiento completo.
- Cliente PC completo, PackMaker y adaptador de paquetes compilados; adaptador verificado.
- Android ARM64 y x86_64 compilados; APK firmado y su firma verificada.
- 116 bibliotecas ELF del APK auditadas: 58 por arquitectura, con las comprobaciones del verificador existente.
- Auditoría completa de diseños y contenido de paquetes PC terminada mediante `build.py core`.

Durante la revisión, el contrato nuevo tenía intercambiados los valores esperados de rojo y verde para el píxel de referencia `0x8421`. Se corrigió la referencia conforme a la fuente original; el decodificador portable no necesitó cambios. Después pasaron los dos contratos de tinte y la batería completa.

APK instalado y validado: `entregas/Metin2-Base-Android.apk`, 343.884.805 bytes, SHA-256 `ecfa4365f6a997832eeffb7f5c7ff4f3147a83169e7fae07f63219dac70fa3ef`. Los resultados estructurados están en `build/resultado-core.json`, `build/resultado-pc.json` y `build/resultado-android.json`; la prueba física completa de las tres escenas se conserva en `verificacion/hito-34.json` y registra `success: true` con el mismo hash del APK.

### Validación física en Samsung SM-S731B

- La instalación de 0.34.0 y la comprobación de arranque pasaron: CPython, diseños originales, paquetes idénticos a PC, botones, Atrás y reanudación.
- `dynamic_shadow_live_smoke.py --serial R5CY93RPZVD` terminó correctamente en ciudad, combate y orilla. Comprobó entrada LAN real, siluetas de mallas animadas, cambios de máscara, sincronización cuerpo/arma, borde blanco, recepción en terreno/objetos, manifiestos y tinte RGB565 local.
- En ciudad se observaron 9 proyectores —cuerpo, arma y 7 NPC—, 69 cambios de máscara, 695.432 draw calls receptores de objetos y 37.703 draw calls con tinte no blanco. La ventana ocupó 9 celdas y 1.179.648 bytes CPU.
- En combate se observaron 65 proyectores —cuerpo, arma y 63 enemigos—, 57 cambios de máscara, 4.393 draw calls receptores de objetos y 343.487 draw calls con tinte no blanco. La ventana ocupó 9 celdas y 1.179.648 bytes CPU.
- En la orilla se observaron 21 proyectores —cuerpo y 20 enemigos; esa variante no llevaba arma—, 22 cambios de máscara, 37.812 draw calls receptores de objetos y 26.365 draw calls con tinte no blanco. La ventana ocupó 6 celdas y 786.432 bytes CPU.
- En las tres escenas el tinte local fue `(0,470588; 0,972549; 0,972549)`, la textura de sombra ocupó 1.048.576 bytes GPU, no hubo errores GL registrados ni recortes por presupuesto.

Se revisaron `build/telefono/npc-sombra-dinamica-ciudad.png`, `npc-sombra-dinamica-combate.png` y `npc-sombra-dinamica-orilla.png`. Las imágenes muestran las siluetas dinámicas sobre el terreno y el cambio de color de los actores; la orilla ofrece la silueta más clara del protagonista. Los edificios se ven integrados en la escena sin un artefacto evidente y los contadores confirman sus draw calls receptores, pero esas tres capturas no aíslan una sombra animada sobre una pared.

Se amplió la búsqueda con `dynamic_shadow_wall_smoke.py`, usando posiciones QA transitables junto a la tienda y después junto a la muralla recta `(475000, 940030)`. Aquel intento capturó seis ángulos con gestos táctiles reales sin mover al personaje, pero la silueta solo se distinguía sobre el suelo. El informe se conserva en `verificacion/hito-34-pared-intento.json`.

El análisis geométrico demostró que `(475000, 940030)` deja la muralla hacia la luz: con el desplazamiento original `(-2165, -1250, 4330)`, la sombra avanza hacia `+X, +Y` de render y no puede alcanzar ese muro. Se añadió al contrato una intersección controlada con una pared vertical: el punto proyectado del cuerpo y su receptor comparten UV, quedan dentro de la máscara y conservan el orden de profundidad. Pasaron el contrato en PC y Android ARM64, además de las 1.125 comparaciones con D3DX.

La prueba física se repitió en `(475000, 939770)`, a 23 unidades de la cara receptora. Se capturaron seis vistas con gestos táctiles reales y el personaje permaneció inmóvil. La revisión de la órbita 5 muestra una silueta oscura y alargada sobre la muralla, alineada con el personaje; queda confirmada la recepción visual sobre objetos. La evidencia está en `verificacion/hito-34-pared.png`, `verificacion/hito-34-pared-visual.json` y `verificacion/hito-34-pared-receptora.json`; los 18 contratos nativos se conservan en `verificacion/hito-34-pared-nativo-android.json`. No se modificó el renderer ni el APK.

Las tres cuentas y personajes QA de la prueba general, y la cuenta del caso controlado, fueron retirados por protocolo. En ambas ejecuciones `temporary_accounts_characters_indexes_removed` es `true`, la puerta temporal quedó retirada y no se conservaron credenciales. No se desplegó una compilación nueva del servidor ni se cambió su balance.

## Comandos

Desde esta carpeta, con Python, JDK y las herramientas nativas ya instalados:

~~~powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p "tests_*.py"
~~~

Si el JDK instalado no está en `PATH`, hay que añadir su carpeta `bin` antes de empaquetar. No se descargan dependencias automáticamente.

Para regenerar el paquete portable de tinte: `python -B herramientas/actor_shadow_assets.py`. El generador copia los RAW originales, registra hashes y exige las 60 celdas. Después hay que recompilar el APK y repetir todas las comprobaciones.

Para repetir la validación física con un teléfono propio conectado, autorizado y desbloqueado:

~~~powershell
python -B herramientas/dynamic_shadow_live_smoke.py --serial R5CY93RPZVD
~~~

La prueba crea y retira sus recursos QA según el flujo documentado. Si una ejecución falla después de crear recursos, hay que usar su informe con `--recover` antes de reintentar.

## Alcance y pendientes

Se completan las dos carencias inmediatas del hito 33: sombras dinámicas sobre edificios/objetos y color de actores bajo sombra. La funcionalidad y su recepción visual sobre una pared están comprobadas en hardware. Siguen pendientes otras clases y familias de enemigos, monturas, más mapas, iluminación completa, LOD y balanceo de árboles, oclusión y colisiones entre actores. Los frontends PC/Android continúan separados sobre componentes compartidos; el renderer nativo de PC no fue sustituido. El port completo sigue en desarrollo.
