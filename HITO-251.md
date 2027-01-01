# Hito 251 · Continuación del combo con el botón mantenido

[APK 1.0.210, código 312](build/qa251/1.0.210.apk). SHA-256 `af017bd6b101c31fd86f6876b8ec3eeec76de72d2ef1d57e813b2b80724eb1ff`. [Firmas v2 y v3](build/qa251/apk-verify.log) y [comprobación del ZIP y de ambas bibliotecas](build/qa251/package.txt).

## Cambio

En el [hito 250](HITO-250.md) dos actualizaciones saltaron la ventana de continuación del primer golpe. [SwordCombo](compartido/include/m2/input/SwordCombo.h) ahora recuerda una muestra de pulsación mantenida dentro del intervalo de entrada anticipada y después de consumir los contactos del paso. La muestra caduca a los 200 ms de animación. Para avanzar el botón debe seguir pulsado y el ataque aún debe estar activo y ser válido. Soltar, cancelar o pasar al siguiente movimiento elimina la muestra. Se mantienen las ventanas de impacto y la validación de toques individuales.

La [prueba de regresión](compartido/tests/sword_combo_test.cpp) reproduce el salto de 525,79 a 646,54 ms, la liberación entre fotogramas, la cancelación y la caducidad. Pasó en [PC](build/qa251/sword.log) y en [Android x86_64 junto con otras tres pruebas nativas](build/qa251/native-android.json).

## Rendimiento

La [caminata con servidor](build/qa251/walk-world.json) usó Android 14 x86_64 con GPU del equipo a 800 × 450. [Captura](build/qa251/walk.png) y [registro](build/qa251/walk.log). Se descartaron los cuatro fotogramas iniciales y el último sin intervalo posterior.

| Caminata | [1.0.208](build/qa249/walk.json) | [1.0.209](build/qa250/walk.json) | [1.0.210](build/qa251/walk.json) |
| --- | ---: | ---: | ---: |
| FPS medios | 9,56 | 20,80 | 21,41 |
| Fotograma mediano | 99,54 ms | 46,00 ms | 44,81 ms |
| Percentil 95 | 131,75 ms | 56,93 ms | 57,28 ms |
| Intervalos de más de 100 ms | 39 de 86 | 0 de 182 | 0 de 198 |
| Interfaz y efectos finales, mediana | 49,61 ms | 1,35 ms | 1,23 ms |

El cambio principal de dibujo fue el envío agrupado del hito 250. La diferencia entre las dos últimas caminatas puede deberse a la variación de carga. En la última, el terreno ocupó 19,05 ms y la preparación gráfica con sombras 10,59 ms de mediana. Falta mantener 30 FPS y validar en teléfono ARM64.

## Pruebas en vivo

La [primera pulsación mantenida](build/qa251/combo2.json) registró los cuatro ataques. Una captura bloqueó la lectura del botón entre 891 y 2000 ms y la prueba no pudo confirmar que seguía pulsado en el segundo paso. El [asistente de prueba](herramientas/combo_live_smoke.py) ahora espera esa evidencia antes de capturar. Pasaron [11 pruebas del asistente](build/qa251/qa-tests.log).

El [primer intento por toques](build/qa251/combo1.json) pasó la comprobación de golpes enlazados y reingreso con tres ataques. El [registro](build/qa251/combo1.log) muestra un toque a los 19,38 ms del tercer paso, anterior al mínimo de 35 ms. Se ajustó el [generador de toques](herramientas/android_qa/ComboTouch.java) para esperar al inicio de cada ventana. La [repetición por toques](build/qa251/combo4.json) completó cuatro ataques, tres entradas en espera y la reconexión.

En la [segunda pulsación mantenida](build/qa251/combo3.json) se registraron los cuatro movimientos y tres ataques enviados. El objetivo ya había muerto al llegar el último impacto. Se conserva el fallo de validación.

La [última pulsación mantenida](build/qa251/combo5.json) pasó con un solo toque, cero entradas en espera, cuatro movimientos sincronizados, cuatro ataques enviados y reingreso. El [registro](build/qa251/combo5.log) muestra que la transición ocurrió dentro de la ventana normal. El salto que motivó el cambio se reprodujo en la prueba nativa. Se verificó la retirada de los accesos y cuentas temporales en los cinco intentos.

En los dos recorridos completos, [los intervalos durante el ataque](build/qa251/combat.json) dieron 9,30 FPS por toques y 14,20 FPS con el botón mantenido. Son muestras de 18 y 28 intervalos con cargas diferentes. [Captura de toques](build/qa251/combo4.png) y [captura de pulsación mantenida](build/qa251/combo5.png).

También pasaron la [prueba de interfaz a 1280 × 720](build/qa251/smoke.json) y la [comprobación del teclado](build/qa251/pan.json), con una separación de 56 píxeles. Se cerraron el emulador y el servidor de prueba.

[Avance total estimado](AVANCE-PORT.md) **62 %**. La validación de ambas modalidades recupera el punto perdido en 1.0.209. Rendimiento se mantiene en 2 de 4.
