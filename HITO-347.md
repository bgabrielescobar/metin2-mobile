# Hito 347 · Jade 1.0.304 · Cámara, animaciones y guerras

[APK Android para LAN](entregas/Jade-1.0.304-LAN-PC/Metin2-Base-Android.apk) · [Gráficas y capturas](build/qa347/informe.html) · [Datos](build/qa347/pacing.json) · [Avance](AVANCE-PORT.md)

## Qué ha cambiado

El [reloj visual](plataformas/android/WorldFrameGate.h) suaviza los saltos de tiempo de la cámara y las animaciones que usan el reloj de escena. Limita el desfase a 20 ms y se reinicia tras intervalos superiores a 50 ms y al cambiar de escena. [GameResources](plataformas/android/GameResources.cpp) conserva el tiempo real para la simulación, los impactos y la conexión. Se recuperó la presentación de EGL de la 1.0.300 tras descartar tres experimentos que reducían los FPS.

La [prueba del filtro](plataformas/android/tests/world_frame_gate_test.cpp) cubre pausas, reinicios, frecuencias simuladas de 60, 90, 120 y 144 Hz y un minuto alternando pasos de 3,33 y 30 ms. En la APK de prueba se registraron el tiempo real entre dibujos, el paso filtrado que utiliza la animación y las presentaciones efectivas de Android.

| Mapa en la 1.0.304 | P95 entre dibujos | P95 del paso visual | Pasos de más de 25 ms antes y después del filtro |
|---|---:|---:|---:|
| Bahía Arena Negra | 31,51 ms | 27,55 ms | 133 → 70 |
| Monte Trueno | 31,38 ms | 28,39 ms | 125 → 78 |

La reducción del 42,6 % corresponde al paso de tiempo visual dentro de la versión nueva. El recuento de intervalos de pantalla superiores a 25 ms pasó de 245 de 1.452 en la 1.0.300 a 266 de 1.412 en la 1.0.304.

| Mapa | FPS 1.0.300 → 1.0.304 | P95 de presentación 1.0.300 → 1.0.304 |
|---|---:|---:|
| Bahía Arena Negra | 59,44 → 57,96 | 30,98 → 31,28 ms |
| Monte Trueno | 59,50 → 57,07 | 31,06 → 31,36 ms |

**La irregularidad de presentación sigue abierta.** Una muestra en reposo de unos 12 segundos por ruta y versión en el mismo emulador Android 14 x86-64, con GPU del PC a 1280 × 720 y 60 Hz. Los dos portales pasaron en las cinco versiones. La carga del equipo y las cachés pueden variar entre pasadas. Falta repetir en el Samsung, sobre todo durante el combate y los giros de cámara.

## Guerras y verificación

El [hito 344](HITO-344.md) documenta la partida de bandera, el retorno a la aldea y el historial del 1–0 con empate oficial. La prueba de dos clientes utilizó la 1.0.301. La 1.0.304 conserva ese marcador y se probó en ambos portales. Las [pruebas 301 y 302](HITO-345.md) y el [ensayo 303](HITO-346.md) explican por qué se descartaron los tres cambios de presentación.

Pasaron [12 pruebas de C++](build/qa347/ctest.log) y [321 de Python](build/qa347/suite-final.log). La [comparación de APK](build/qa347/comparison.json) confirmó el mismo código y 13.008 entradas comunes. La versión interna 406 incluye ARM64 y x86-64, con firmas de depuración v2 y v3. La [LAN](build/qa347/lan.log) conserva 192.168.0.6. Se cerró el contenedor temporal, se retiró el emulador y se recuperaron 4,46 GB al eliminar las APK intermedias y sus archivos auxiliares. Se conservaron la referencia 1.0.300 y las mediciones.

**Avance estimado del port · 96 % (+0).** Pendientes de validación en el teléfono el entorno gráfico, el audio, el marcador de guerra, la fluidez y la estabilidad prolongada.
