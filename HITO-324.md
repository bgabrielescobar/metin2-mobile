# Hito 324 · Jade 1.0.278 · Partículas y combate con cinco jugadores

[Avance del port](AVANCE-PORT.md) **92 %** (+0). El teléfono físico y la comparación visual con PC siguen pendientes.

## Android · código 380

- [APK para el servidor habitual 192.168.0.8](entregas/Jade-1.0.278/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.278/Metin2-Base-Android.apk.sha256). Sin prueba de conexión a esta dirección.
- [APK probada en la LAN con 192.168.0.3](build/qa324/Metin2-Base-Android.apk) · [SHA-256](build/qa324/Metin2-Base-Android.apk.sha256).

Se compilaron [ARM64](build/qa324/arm64-v8a.log) y [x86_64](build/qa324/x86_64.log). Las [verificaciones del empaquetado](build/qa324/package.log) incluyen firma de depuración v2 y v3, alineación de 4 bytes, hash de las bibliotecas y coincidencia de tamaño, CRC y método de compresión de 12 985 archivos en cada variante respecto a 1.0.277. Persisten tres avisos del compilador de inicialización de campos en OffensiveUi y AmbushEffects.

## Dibujo de partículas

[EffectView](plataformas/android/EffectView.cpp) agrupa los vértices por textura conservando su orden. Reutiliza 101,25 KiB por hilo de dibujo en lugar de construir vectores temporales para cada textura. El búfer de la GPU conserva su capacidad de 2 048 vértices. Si se supera, la transferencia se corta al terminar un triángulo. Así se resuelve el caso de 160 partículas de tres caras con una sola textura, que requiere 2 880 vértices.

[EffectPass](plataformas/android/EffectPass.h) reutiliza los ajustes de cámara, área de dibujo, profundidad, mezcla, programa y textura entre capas consecutivas. Al terminar una pasada anidada se invalida la caché de la externa porque pueden haber cambiado los uniformes.

## Prueba gráfica aislada en emulador

[Prueba de partículas](herramientas/android_qa/particle_pass_test.cpp) a 128 × 128, con cuatro capas, dos programas y lecturas de píxeles fuera del intervalo medido. Se alternó qué versión corría primero en seis pares de ejecuciones. Para cada escena se descartaron dos fotogramas de calentamiento y se tomó la mediana de diez mediciones con glFinish. La tabla recoge la mediana de esas seis medianas. [Mediciones](build/qa324/gpu.json).

| Partículas por capa | Texturas | Transferencias antes → ahora | Llamadas de dibujo | Tiempo anterior → actual | Reducción |
|---|---:|---:|---:|---:|---:|
| 32, orientaciones variadas | 16 | 64 → 4 | 64 → 64 | 12,42 → 6,30 ms | 49,2 % |
| 160, dos entradas inválidas | 16 | 64 → 4 | 64 → 64 | 11,64 → 6,60 ms | 43,3 % |
| 160, tres caras | 16 | 64 → 8 | 64 → 68 | 11,34 → 6,99 ms | 38,4 % |
| 112, tres caras | 1 | 4 → 4 | 4 → 4 | 7,08 → 6,57 ms | 7,3 % |

Coincidieron los píxeles de las [48 comparaciones por ejecución](build/qa324/new-6.log). La división de las 160 partículas de una textura también coincidió con dos dibujos explícitos de 80. En la escena de una textura, la medición preliminar fue más lenta ([antes](build/qa324/old.log) y [después](build/qa324/new.log)). La variación entre corridas impide garantizar una mejora para ese caso. [Prueba de 16 capas y cámara anidada](build/qa324/effect_test.log).

## Combate en la LAN

Se utilizó un cliente Android x86_64 en el emulador con toques automatizados y cuatro clientes de Windows. Se compararon dos sesiones completas del perfil magic con cada versión, sin capturas de pantalla durante el intervalo. [Datos de la comparación](build/qa324/comparison.json).

| Versión | Dibujos del personaje por segundo | Fotogramas con estelas |
|---|---|---|
| 1.0.277 | 24,78 y 15,81 | 10 y 4 |
| 1.0.278 | 38,03 y 36,95 | 14 y 10 |

Cada intervalo dura unos 2,6 segundos. En las cuatro sesiones coincidieron cuatro proyectiles en vuelo y se observaron eventos de daño en los cinco clientes. El contador de dibujo mide trabajo del motor. No mide la presentación de fotogramas en la pantalla. La carga del PC varió durante las compilaciones. La muestra es demasiado pequeña para predecir la ganancia en el teléfono.

## Pruebas de varias rondas e incidencias

Se añadieron opciones de 1 a 6 rondas cada 35 segundos a [la prueba de combate](herramientas/volley_live_smoke.py) y a [los clientes de Windows](compartido/tests/game_probe.cpp). Android hace un ataque por toque al principio y los otros cuatro jugadores siguen atacando en cada ronda. Se comprueban la continuidad de la partida, la presencia de los compañeros, el aumento de los dibujos y las estelas, los impactos y la liberación de las instancias. Las máscaras de habilidades son acumulativas. Los eventos de daño del protocolo se observan por objetivo y tiempo, sin identificación del atacante. Se informa de la memoria PSS del proceso después de las rondas completas.

- En la [primera sesión con varias rondas](build/qa324d/result.json) murió el personaje local a los 50,67 s. Se excluyó de la comparación.
- Con la reserva opcional de 12 000 de vida y 1 200 de maná en los cinco personajes temporales, [el perfil magic](build/qa324h/result.json) alcanzó ocho impactos y ocho liberaciones en pantalla. El cliente de la habilidad 80 salió con código 149 en la segunda ronda al no observar otro evento de daño positivo.
- [En el perfil venom](build/qa324e/combat.json) faltó el dibujo de la garra en vuelo aunque se enviaron a dibujar la estela y el impacto. [Diagnóstico y corrección](HITO-325.md).
- [En el perfil classic](build/qa324f/combat.json) se observaron cuatro eventos de daño remoto y ninguno para el ataque táctil. Se conserva el intento fallido.
- [Perfil classic con reserva](build/qa324i/result.json). Se completaron [la primera ronda](build/qa324i/combat.json) y [la segunda](build/qa324i/combat-2.json), con cuatro eventos remotos nuevos en cada ronda. La [memoria PSS](build/qa324i/stability.json) pasó de 259 549 KiB a los 20,03 s a 264 804 KiB a los 54,72 s. Durante la tercera, el cliente 2 no confirmó un objetivo de su cuadrante antes del límite (código 144). No se completaron las cuatro rondas. Dos muestras de memoria son insuficientes para establecer una tendencia.

Los ensayos con reserva miden el funcionamiento de los efectos mientras el personaje permanece vivo. No acreditan una partida de dificultad normal ni una prueba de varias horas en el Samsung.
