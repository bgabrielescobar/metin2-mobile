# Hito 17 — animaciones compartidas, Android 0.17.0

Android **0.17.0 instalado y probado** en Samsung SM-S731B, ARM64/API 36,
2340 × 1080. Código de versión 18. PC completo y Android ARM64/x86_64 compilan.
La certificación del APK exacto está en `verificacion/hito-17.json`.

El APK baja de **495.289.370 a 319.589.686 bytes**, 175.699.684 bytes menos
(**35,47 %**). Los datos de armaduras pasan de 359.257.493 a 61.778.235 bytes
sin comprimir. Conservan las mismas 60 geometrías, 136 apariencias, 544 objetos
y 158 texturas. No se agregaron controles ni recursos visuales nuevos.

## Qué cambia

Antes cada armadura almacenaba todas las posiciones y normales de cada cuadro,
repitiendo el movimiento del esqueleto. Ahora hay 60 mallas ponderadas y solo
24 clips de huesos compartidos: idle/walk/run de ocho variantes de personaje.
La dependencia tiene 243 archivos en lugar de 339.

`M2SKIN` conserva posición, normal, UV, pesos originales de hasta cuatro huesos,
índices y materiales. `M2BONES` guarda las matrices compuestas originales en el
mismo orden y tiempo de muestreo. Se conservan float32, cuadros y duraciones;
no se reducen muestras ni se cuantizan posiciones. Las texturas y la
clasificación de opacidad del hito 16 se conservan exactamente.

El código de `compartido/src/Skinning.cpp` lee estos formatos y reconstruye los
clips al cargar el equipo. Los tres clips de huesos de la raza se leen una vez
y se reutilizan entre armaduras. La reconstrucción produce el mismo formato
de poses que ya usa `CharacterView`, conservando el reloj/interpolación y la
sincronización con el arma. El intercambio del personaje sigue siendo atómico
cuando malla, clips y texturas están preparados.

**Esta fase reduce almacenamiento, no los buffers de poses GPU.** La memoria
gráfica y las poses CPU reconstruidas mantienen el esquema anterior; la caché
de huesos añade una pequeña reserva CPU. No hay reconstrucción esquelética por
cuadro. El formato queda preparado para una futura implementación en GPU,
que todavía no existe.

## Verificación

Pasaron **30 contratos CTest y 114 comprobaciones Python**, las auditorías de
116 bibliotecas ELF ARM64/x86_64, doce PCK, las dependencias históricas de
cuerpo/actores/armas y las 158 texturas. Los lectores nuevos rechazan truncados,
desbordamientos, rutas inválidas, pesos/huesos incorrectos, matrices no finitas
o no afines, incompatibilidad de esqueletos y reconstrucciones fuera del
presupuesto. Una falla vacía la salida.

La comparación recorre los **180 clips y 12.485.260 vértices de poses** frente
a la versión 0.16.0. UV, índices, materiales, cuadros y tiempos coinciden. El
error máximo de posición es **0,00006103515625 unidades** y el de normal
**0,0000002980232239**. Se comprueba además que cada malla sea idéntica entre
clips y que las armaduras de una raza compartan exactamente los mismos bytes
de matrices. El SDK puede variar últimos bits según su ruta SIMD/asignaciones;
esas diferencias se miden en lugar de afirmar igualdad binaria de las poses.

La prueba física usó las dos fixtures ordinarias propias de las fases
anteriores. Confirmó ocho operaciones sin rechazo ni timeout, cofre real,
equipar/retirar/reequipar espada y armadura +5, caminar sincronizado, consultar
y cerrar la tienda, y dos entradas nuevas del teléfono. Una entrada siguió al
cierre de sesión por pasar Android al fondo. Se observó el backend
`shared_skeleton_v1` reconstruyendo tres clips, también tras ambas entradas.

La medición de una recarga de armadura fue **18.895 microsegundos** (incluye
preparación/carga gráfica), con 190.593 bytes de malla y 316.160 bytes de caché
de huesos. Es una observación del guerrero/equipo inicial, no un benchmark
general ni una comparación de FPS.

Una sesión nueva del protocolo confirmó los siete objetos, sus sockets y
atributos, 10000 Yang y 90 casillas/rango 0. Las cuentas, personajes, objetos,
índices y cachés temporales se eliminaron por el protocolo normal y se retiró
la marca QA. Se revisaron seis capturas del APK exacto. Solo guerrero masculino
y equipo inicial recibieron prueba visual; las demás combinaciones pasan la
comparación numérica.

## Comandos, desde metin2-local

```powershell
# Solo para regenerar datos: SDK/recursos originales y referencia del hito 16.
& 'C:\BuildTools2022\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' -S proyecto-multiplataforma/herramientas/skin_converter17 -B proyecto-multiplataforma/build/skin-export17 -G 'Visual Studio 17 2022' -A x64
& 'C:\BuildTools2022\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build proyecto-multiplataforma/build/skin-export17 --config Release
python -B proyecto-multiplataforma/herramientas/skinned_assets.py

# Compilar desde fuentes y dependencias ya exportadas.
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py pc
python -B proyecto-multiplataforma/herramientas/build.py android --apk
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py

# Servidor activo y teléfono conectado/desbloqueado.
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/skin_live_smoke.py
# Tras revisar las seis capturas y reunir las auditorías del mismo APK:
python -B proyecto-multiplataforma/herramientas/verificar_animaciones_entrega.py --capturas-revisadas
```

La guía de `entregas/hito-17/LEEME.md` identifica fuentes, APK y seis
dependencias. `armaduras-esqueleticas` sustituye la dependencia grande de
armaduras para construir el APK. Se puede extraer opcionalmente el ZIP del
hito 16 en `dependencias/armaduras-android` para repetir toda la comparación
histórica. Los 30 contratos/114 comprobaciones incluyen esa referencia y los
recursos originales del entorno; en un árbol sin referencias opcionales se
registran menos fixtures CTest. El APK se reconstruye sin esa dependencia
grande ni el SDK de conversión.

## Límites y continuación

Se mantienen las 72 combinaciones raza/forma sin recursos originales completos
y el cuerpo base de respaldo con diagnóstico de no soportadas. Siguen
pendientes combate, mundo completo, equipo remoto/disfraces, monturas, brillos
y animación esquelética en GPU. El lector/reconstructor común compila para PC
y Android; los frontends siguen separados. No se despliega el ejecutable PC
compilado ni se cambia/reinicia el servidor.
