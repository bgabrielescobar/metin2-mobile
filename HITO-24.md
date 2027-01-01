# Hito 24 — Anillos originales de Giro de espada, Android 0.24.0

Instalado y probado en el Samsung SM-S731B. Se revisaron las nueve capturas finales: el anillo se ve alrededor del personaje durante Giro y desaparece después. Pasaron 42 contratos CTest, 138 comprobaciones Python, seis contratos nativos y la prueba LAN con reentrada y limpieza completas. PC y Android ARM64/x86_64 compilan. La certificación se registra en `verificacion/hito-24.json`; el APK y las fuentes quedan en `entregas/hito-24/`.

## Comportamiento

Esta fase incorpora los dos emisores de `palbang_spin.mse` y sus texturas DDS originales. No modifica el daño, el radio, los impactos, el maná, la recarga ni las reglas del servidor de Hito 23. El efecto se añade a la animación de Giro ya existente.

El evento de la animación comienza a los 0,676923 s. Ambos emisores empiezan 0,208 s después y generan partículas según su tasa original: un máximo simultáneo de una partícula blanca y dos rojizas. Las curvas originales controlan el tamaño y el alfa. La rotación usa la tabla `TimeEventRotation` (−1000 y −1500 grados/s), no el campo `RotationSpeed=500`, porque `RotationType=1` utiliza esa tabla en el cliente original. Se conservan MODULATE y la mezcla SRCALPHA/ONE.

El muestreo compartido programa nacimientos a intervalos de 1/tasa y descarta emisiones cuando se alcanza el límite de partículas vivas. No acumula partículas según la cantidad de fotogramas dibujados ni crea ráfagas atrasadas tras una pausa. Es una reproducción determinista del subconjunto soportado, no una comparación píxel a píxel del emisor original, cuyo paso depende de los fotogramas.

El guerrero masculino usa la trayectoria exportada de `Bip01 Footsteps`. El SDK confirmó que ese hueso no existe en el modelo femenino: se conserva la alternativa original de `ActorInstanceAttach.cpp`, que utiliza la matriz del personaje. No se sustituye por un hueso diferente. Se comparan las muestras de la unión con el mismo fotograma del cuerpo.

La representación usa la cámara del terreno y prueba de profundidad, sin escribir profundidad, y restaura el estado GL al terminar. El núcleo de efectos es C++ compartido y compila en PC y Android; la representación GLES se integra en el frontend Android. El cliente PC clásico mantiene su motor de efectos existente.

## Recursos y límites

- Cinco archivos de datos/texturas/unión más el manifiesto: 168.368 bytes de datos exportados.
- Dos texturas originales: 327.680 bytes RGBA en GPU, dentro de un presupuesto de 2 MiB.
- Dos emisores y hasta tres partículas vivas; no se aumenta el presupuesto de animaciones o poses.
- Solo emisores puntuales estacionarios, planos, unidos al personaje, no cíclicos y con mezcla aditiva. Se rechazan propiedades no soportadas en la conversión.
- Quedan pendientes `palbang_sword.mse` (efecto del filo), otras variantes/tipos de MSE, barrido de daño del arma, empuje visual, otras habilidades/clases y mundo completo.
- La observación en el teléfono cubre guerrero masculino. La variante femenina tiene comprobación de archivos, SDK y lectores, sin afirmar prueba visual.

## Comprobaciones

42 contratos CTest: los 40 anteriores y dos de efectos (datos malformados, truncamientos, límites, curvas, tiempo de nacimiento, expiración y archivo original). Ocho comprobaciones Python nuevas para recursos originales, propiedades no soportadas, cambios de textura y rutas inseguras, además de las 130 anteriores. PC completo y Android ARM64/x86_64 compilan. Auditorías de 12 entradas originales para efectos, regresión de Giro/habilidades/combos y 116 ELF con alineación de 16 KiB.

La ejecución LAN usa dos cuentas nuevas propias. Prepara nivel 5/doctrina/puntos antes de la primera selección con guardas completas; aprende con `/skillup` desde la UI, abre el cofre normal y equipa las piezas +5. Verifica daño recibido sin ataques básicos, recarga, aprendizaje persistido y limpieza por el protocolo normal. No modifica jugadores existentes ni el balance y no requiere desplegar binarios del servidor.

## Resultado físico

El APK probado ocupa 323.085.891 bytes y tiene SHA-256 `ac99aff6fe7a8661a4917bd65bd5ce57d7d998e7f2f4857de71962c06635d78f`. Durante la captura de Giro se habían observado los dos tipos de partícula, once dibujados del efecto sincronizados con el cuerpo y 29 quads acumulados. La revisión visual confirmó el anillo; las capturas posteriores y el estado recibido confirmaron su desaparición.

El mismo lanzamiento realizó un acercamiento, diez solicitudes de impacto a enemigos distintos y recibió un evento de daño positivo. La vida del objetivo pasó de 100 % a 0 %. Se observaron 237 dibujados de cuerpo/arma sincronizados y ningún ataque básico. El paquete de daño no identifica al atacante ni certifica individualmente las diez solicitudes. La conexión nueva conservó Giro en nivel 1 y los tres puntos restantes; Aura y Berserk pasaron la regresión.

Los dos personajes, sus cuentas, índices, cachés y puerta temporal de pruebas se retiraron. Los seis contratos nativos se ejecutaron después de la última prueba LAN; sus ejecutables y datos temporales se eliminaron y se comprobó el estado vacío del efecto al salir. No se cambió el servidor ni su balance durante esta fase.

La primera captura del lanzamiento llegó después de terminar el efecto porque una inspección adicional de visibilidad consumía su ventana breve. El comprobador ahora captura inmediatamente después de observar los dos emisores; la comprobación de visibilidad sigue haciéndose antes de la pulsación. No se alargó la animación ni se cambió el efecto para facilitar la prueba.

## Archivos

- `compartido/include/m2/effects/FlatEffect.h` y `compartido/src/FlatEffect.cpp`: datos y muestreo compartidos.
- `plataformas/android/EffectView.cpp`: representación GLES con las texturas originales.
- `plataformas/android/EffectUi.inc`: ciclo del efecto, unión al cuerpo y diagnóstico.
- `herramientas/flat_effect_assets.py`: conversión del subconjunto MSE y comprobación de huesos con el SDK existente.
- `dependencias/efectos-giro/`: datos convertidos y texturas originales exactas.
- `herramientas/flat_effect_live_smoke.py`: prueba LAN con captura inmediata de la animación.

## Comandos

Desde `metin2-local/proyecto-multiplataforma`:

```powershell
python -B herramientas/flat_effect_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_efectos.py
python -B herramientas/verificar_recursos_giro.py
python -B herramientas/verificar_recursos_habilidades.py
python -B herramientas/verificar_recursos_combo.py
python -B herramientas/verify_python_artifacts.py
python -B herramientas/android_smoke.py --install --exercise
python -B herramientas/flat_effect_live_smoke.py
python -B herramientas/flat_effect_native_smoke.py
```

Después de revisar las nueve capturas de la ejecución final:

```powershell
python -B herramientas/verificar_hito24.py --capturas-revisadas
python -B herramientas/entregar_hito24.py
```

Si se interrumpe una prueba con cuentas pendientes:

```powershell
python -B herramientas/flat_effect_live_smoke.py --recover build/resultado-world-live-android.json
```

Las entregas anteriores se conservan en sus carpetas. SDK y compiladores se instalan aparte; las seis dependencias históricas se reutilizan para reconstruir la entrega.
