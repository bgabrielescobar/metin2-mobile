# Hito 247 · Sincronización de combos antes de la interfaz

[APK 1.0.207, código 309](build/qa247/1.0.207.apk). SHA-256 `a122048f63d9040784bef406b90d87d26a9d9eeea375ef948a3653e1a5b729f1`. Firmas v2 y v3, ZIP, bibliotecas ARM64 y x86_64, catálogo e iconos verificados.

## Combos

La versión conserva la reutilización del estado de dibujo y el avance con pulsación mantenida del [hito 246](HITO-246.md). Ahora comprueba también el contacto después de dibujar los marcadores y antes de la interfaz. Así puede procesar un golpe que ya entró en su ventana durante el dibujo. Los plazos originales se mantienen. Una prueba nativa reproduce el salto de 6 a 406 ms con una comprobación intermedia a 300 ms y verifica un solo contacto.

| Sesión en Android 14 x86_64 con servidor local | Toques | Entradas en espera aceptadas | Pasos sincronizados | Ataques enviados | Paquetes de daño al objetivo | Reingreso |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| [Separados](build/qa247/combo1.json) | 4 | 3 | 4 | 4 | 2 | Correcto |
| [Mantenido](build/qa247/combo2.json) | 1 | 0 | 4 | 4 | 2 | Correcto |

El [primer registro](build/qa247/combo1.log) muestra el contacto a 223,14 ms en la nueva comprobación antes de la interfaz. Tanto en ese registro como en el [segundo](build/qa247/combo2.log) hubo un impacto por paso, sin contactos tardíos ni movimientos rechazados. Las dos sesiones retiraron sus cuentas y accesos temporales. Se probó una vez cada modalidad en esta APK. Queda repetirlas en sesiones largas y en teléfono ARM64.

## Rendimiento

Medianas en la [caminata con servidor](build/qa247/final-world.json) a 800 × 450 en el emulador, descartando cuatro fotogramas iniciales. Se conserva el [registro final](build/qa247/final.log).

| Versión | Intervalos | Fotograma | Sombras | Interfaz y efectos finales |
| --- | ---: | ---: | ---: | ---: |
| [1.0.205](build/qa246/before.json) | 73 | 148,35 ms | 55,52 ms | 50,27 ms |
| [1.0.206](build/qa246/after.json) | 76 | 124,07 ms | 50,79 ms | 40,80 ms |
| [1.0.207](build/qa247/final.json) | 67 | 158,71 ms | 64,88 ms | 51,42 ms |

La mejora inicial no se sostuvo. La última caminata tardó un 7 % más por fotograma que la referencia, equivalente a 6,3 FPS. La carga del equipo y los actores variaron entre sesiones. En las [visitas con combate](build/qa247/combat-times.json) las medianas fueron 174,08 y 171,02 ms. La siguiente prueba debe aislar el coste de las sombras con la misma cámara y escena.

Pasaron [434 pruebas Python](build/qa247/python.log) y [cuatro pruebas nativas Android](build/qa247/native-android.json). La optimización compartida cuenta con [77 comprobaciones de dibujo con OpenGL simulado](build/qa246/ui-test.log).

La [prueba de interfaz](build/qa247/smoke.json) a 1280 × 720 pasó con botones, Atrás y reanudación. La [medición del teclado](build/qa247/pan.json) confirmó 56 píxeles de separación en la [pantalla de acceso](build/qa247/teclado.png).

[Avance total estimado](AVANCE-PORT.md) **62 %**. Combos pasa de 2 a 3 por la verificación de ambas modalidades con servidor. Rendimiento permanece en 2.
