# Hito 321 · Menos pausas al lanzar habilidades en grupo

[Avance del port](AVANCE-PORT.md) **92 %** (+0). El apartado de otros jugadores y efectos remotos sigue en 3 de 4. Falta contrastarlo con el cliente de PC y validarlo en un teléfono físico.

## Jade 1.0.275 · código 377

- [APK para la dirección usada en el ensayo, 192.168.0.3](build/qa321/Metin2-Base-Android.apk) · [SHA-256](build/qa321/Metin2-Base-Android.apk.sha256).
- [APK para la dirección habitual del proyecto, 192.168.0.8](entregas/Jade-1.0.275/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.275/Metin2-Base-Android.apk.sha256). Esta conexión queda pendiente de prueba.

[ARM64](build/qa321/arm64-v8a.log) y [x86_64](build/qa321/x86_64.log) compilados. Se comprobaron la [firma, la alineación y el contenido](build/qa321/package.log) de las dos APK de desarrollo. Se conservaron los 12.985 archivos heredados de cada variante, incluida su configuración de red. La prueba de juego se hizo en el emulador x86_64 de Android 14, a 2280 × 1080.

## Diagnóstico y cambio

En la [versión 1.0.274](HITO-320.md), las estelas remotas coincidían durante un solo fotograma, incluso sin capturar la pantalla. Al dibujar cada capa, el motor leía de nuevo el estado de OpenGL ES, enviaba las partículas y restauraba los parámetros.

[EffectPass](plataformas/android/EffectPass.h) conserva el estado del mundo durante una serie de dibujos consecutivos. Para las capas de vuelo e impacto posteriores al mundo, guarda el estado gráfico al recibir el primer dibujo válido y lo restaura al terminar la serie. [EffectView](plataformas/android/EffectView.cpp) mantiene el orden y la mezcla de los dibujos, y sigue restaurando el estado en cada llamada independiente.

## Comprobaciones

En la [prueba gráfica](herramientas/android_qa/effect_pass_test.cpp), dos texturas y dos modos de mezcla alternaron en 16 capas. Se descartaron dos iteraciones de calentamiento y se midieron seis por modalidad. La mediana bajó de 206,003 a 19,191 ms. Se compararon todos los píxeles de la superficie de 128 × 128 y se verificó la restauración del estado gráfico. [Registro](build/qa321/effect_test.log). Este resultado solo mide el coste del ensayo gráfico.

En la [partida de prueba](herramientas/volley_live_smoke.py), dos suras y dos chamanas manejados por clientes nativos de Windows atacaron a monstruos distintos. El quinto personaje, un sura, entrenó Golpe oscuro y lo lanzó mediante entradas táctiles automatizadas en Android. Se comprobó el daño confirmado por los cinco clientes, el pico de proyectiles en vuelo, las retiradas de efectos y la desconexión de los cuatro atacantes.

## Rendimiento durante la descarga

El [comparador](herramientas/compare_volley.py) toma las muestras más próximas a 15,8 y 18,5 segundos desde que los cuatro clientes detectan al observador. Se eligió el tramo común de registro continuo. La primera partida optimizada no tenía una muestra a 15,5 s. Se divide el incremento del contador de dibujos del personaje local entre el tiempo observado. Este contador no mide los fotogramas que presenta la pantalla.

| Partida sin captura | Intervalo real en segundos | Dibujos | Dibujos/s | Fotogramas con estela | Pico en vuelo | Atacantes con daño confirmado |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [1.0.274](build/qa320c/result.json) | 15,828–18,515 | 45 | 16,75 | 1 | 4 | 5 |
| [1.0.275 A](build/qa321a/result.json) | 15,766–18,485 | 115 | 42,29 | 5 | 4 | 5 |
| [1.0.275 B](build/qa321b/result.json) | 15,828–18,485 | 137 | 51,56 | 13 | 4 | 5 |

[Comparación en JSON](build/qa321/comparison.json) · [Muestras anteriores](build/qa320c/samples.json) · [Muestras A](build/qa321a/samples.json) · [Muestras B](build/qa321b/samples.json).

En ambas repeticiones de la nueva versión, los cuatro proyectiles remotos impactaron y liberaron sus espacios sin duplicados ni caducidad forzada. El quinto personaje lanzó un ataque táctil con consumo de maná y daño. Los cuatro atacantes remotos abandonaron el mundo y el personaje local siguió animado. La [comprobación final](build/qa320/cleanup.log) registró cero cuentas, personajes, índices y objetos en la base temporal.

La posición de los monstruos, la carga del equipo anfitrión y la cadencia de lectura varían entre partidas. El resultado es una mejora observada en un combate breve con las habilidades 76 y 91. Quedan la comprobación de las otras siete trayectorias, el contraste visual con PC y las sesiones prolongadas en el Samsung.

