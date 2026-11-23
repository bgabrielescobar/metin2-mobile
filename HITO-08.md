# Hito 08 — movimiento táctil y animaciones originales

Versión **0.8.0 instalada y verificada el 30 de octubre de 2026**, en SM-S731B, ARM64 y API 36. Se puede tocar el terreno para caminar; el personaje busca una ruta libre, la cámara lo sigue y al llegar vuelve al reposo. La posición final fue confirmada por el servidor en otro login.

## Uso

Entra con una cuenta del servidor LAN, selecciona un personaje situado en alguna de las tres ciudades iniciales y pulsa Empezar. Toca una zona del terreno para caminar. El botón **Correr** cambia al modo de carrera; pasa a llamarse **Caminar** para volver al modo anterior. Ambos usan los botones originales del juego. Volver termina la sesión y regresa al acceso.

La prueba física cubre caminar y detenerse con el guerrero masculino base. La carrera está implementada y sus clips están comprobados por el lector y los contratos; todavía no se probó físicamente. Otros siete modelos y x86_64 también quedan sin prueba visual física.

## Implementación

El toque genera un rayo desde la cámara hasta la primera superficie visible del terreno original. A* busca una ruta en los atributos de 100 unidades del mapa: respeta ATTR_BLOCK, no corta esquinas bloqueadas y permanece en la celda de 25.600 × 25.600 unidades cargada. Admite salir del bloque inicial si la aparición cae sobre uno; el destino debe estar libre.

El movimiento local avanza según la acumulación y duración de los MSA originales, ajustado por POINT_MOV_SPEED. La altura se interpola con los mismos triángulos del terreno. La cámara y el modelo comparten coordenadas +X, -Y y altura. El renderer carga reposo, caminar y correr de la raza recibida del servidor; comparte UV, índices, materiales y texturas entre clips y cambia las poses sin recargar texturas.

Cada 125 ms se intenta enviar CG_MOVE con la posición alcanzada y la rotación, usando el reloj del servidor sincronizado por KEY/PING. La llegada envía FUNC_WAIT. Los comandos originales /set_walk_mode y /set_run_mode cambian el modo del servidor. Los destinos futuros no se envían como si ya se hubieran alcanzado. Una posición recibida del servidor tiene prioridad; si sale de la celda cargada, se cancela la ruta y se pide volver a entrar.

Los contadores de paquetes enviados solo acreditan transporte. La confirmación se hace desconectando y seleccionando de nuevo el personaje: el MAIN de esa sesión devuelve la posición guardada por el servidor. SQL directo puede mostrar una posición antigua mientras el daemon conserva su caché.

## Modelos y recursos

El conversor Windows usa el SDK Granny incluido para muestrear los **24 clips originales** de las ocho razas: idle, walk y run. Android recibe M2MODEL v1 y reproduce las poses mediante GLES3. No se ejecuta Granny en Android. El manifiesto registra hashes del SDK, conversor, MSM, MSA, GR2 y texturas.

La dependencia contiene **49 archivos**: un manifiesto y 24 pares modelo/metadata. Las topologías de los tres clips coinciden por raza. Las ocho animaciones idle conservan los mismos bytes del hito 07. Se comprobaron 96 recursos fuente y 24 texturas únicas contra PC.pck/pc2.pck y root.pck; los diez PCK del APK coinciden con los originales actuales.

| Código | Función |
|---|---|
| `compartido/src/TerrainNavigation.cpp` | Altura, raycast, proyección y A* |
| `compartido/src/AnimationSet.cpp` | Compatibilidad, presupuesto y reloj de clips |
| `compartido/src/GameClient.cpp` | MOVE/WAIT, modo caminar/correr y reloj de red |
| `plataformas/android/GameResources.cpp` | Toque, ruta, predicción y controles originales |
| `plataformas/android/TerrainView.cpp` | Cámara que sigue al personaje |
| `plataformas/android/CharacterView.cpp` | Buffers residentes y cambio de animación |
| `herramientas/world_live_smoke.py` | QA temporal, movimiento y confirmación por MAIN fresco |

## Comprobaciones

- 17 contratos CTest: protocolo cifrado, movimiento, alturas, obstáculos, raycast, interpolación, compatibilidad de clips y modelos originales.
- 32 guardas QA con mocks: propiedad de cuentas temporales, recuperación, limpieza y validación de la evidencia de movimiento.
- Una copia aislada de la dependencia exportada pasó cuatro contratos de modelos/animaciones sin las carpetas previas de modelos en build; CMake encuentra los 24 clips en dependencias/modelos-android.
- ARM64 y x86_64 compilados; 116 bibliotecas con ABI, dependencias, alineación de 16 KiB y bytes del APK verificados.
- Mismo APK instalado: acceso, teclado, diseños originales, botones, Atrás, Inicio/reanudación y recreación EGL comprobados en las pantallas iniciales.
- Recorrido físico en Shinsoo: 13 MOVE, un STOP, dos cambios de clip, una llegada y 363,176 unidades recorridas por la ruta. La posición pasó de (459540,953709) a (459890,953709). Un MAIN nuevo devolvió exactamente el destino, sin necesitar la tolerancia de tres unidades.
- La cuenta QA Windows también confirmó su destino con otro MAIN. Las dos pruebas terminaron con borrado por protocolo, cachés e índices retirados y ninguna credencial persistida.
- Captura revisada: `verificacion/hito-08-movimiento.png`. Informe con hashes y comprobaciones: `verificacion/hito-08.json`.

## Reconstruir y probar

Desde `metin2-local`, después de extraer los ZIP de fuentes, recursos, modelos y CPython conservando sus rutas:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py android --apk --server-host 192.168.0.7 --auth-port 11000 --game-port 11011
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --verify-movement --timeout 60
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --android-only --verify-movement --timeout 60
```

Usa la IPv4 LAN real del servidor si cambia. Continúan Java 21, SDK android-34, NDK r27d, build-tools 34.0.0 y D8 36.1.0. La clave de firma de desarrollo se genera localmente y no se exporta.

`herramientas/Verificar Android 08.cmd` agrupa instalación y prueba física del movimiento. Esos mismos comandos Python se ejecutaron directamente en esta sesión; el CMD no se ejecutó. Solo crea y elimina su propio personaje temporal ordinario, nunca utiliza personajes personales.

Para regenerar los modelos a partir de los GR2/MSA originales completos y el SDK Windows incluido:

```powershell
python -B proyecto-multiplataforma/herramientas/model_converter7/export_models.py
python -B proyecto-multiplataforma/herramientas/export_model_bundle.py
```

La salida actual es `build/model-assets-hito08`. Para reconstruir desde una entrega basta el ZIP en `dependencias/modelos-android`; no hace falta reconvertir. `--model-root RUTA` elige otra ubicación.

Si una prueba se interrumpe y el informe indica limpieza pendiente, conserva el informe y recupera únicamente su cuenta QA:

```powershell
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --recover proyecto-multiplataforma/build/resultado-world-live-android.json
```

## Pendiente

El terreno aún utiliza el minimapa como textura provisional, y solo se carga una celda. Los bordes negros pertenecen al terreno no cargado. Faltan carga continua de celdas, materiales por capas, edificios, vegetación, otros jugadores/NPC/enemigos, apariencia equipada, combate y los sistemas de inventario, habilidades y misiones. El nuevo movimiento es una base comprobada para continuar el port, no una versión completa del juego.

La entrega está en `entregas/hito-08/LEEME.md`. El servidor y el cliente jugable de PC no se desplegaron ni reiniciaron en este hito.
