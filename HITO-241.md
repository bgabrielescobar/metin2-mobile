# Hito 241 · Tiempo de ataque en Android

[APK 1.0.201, código 303](build/qa241/1.0.201.apk) para ARM64 y x86_64. SHA-256 `c5b1dd68b65d68647ae69903b2889b95c5c1f9960c775c59bbde2041c145d63c`. Pasaron la verificación de firma v2 y v3 y la comprobación del ZIP. Ambas bibliotecas, el catálogo y los iconos coinciden con sus originales locales.

## Cambios

Cada golpe usa un reloj monotónico desde el inicio de su animación, incluido cada paso de un combo. Antes, el primer avance podía contar el intervalo anterior al toque. Se conservan la velocidad del personaje y las ventanas de impacto originales, incluido el rechazo de impactos tardíos.

Las sombras y el terreno reutilizan la lectura inicial del estado de OpenGL que comparten los edificios, los árboles y el cielo. El terreno mantiene su propia restauración de texturas adicionales y profundidad. Las sombras conservan la restauración del framebuffer y de la configuración de lectura.

## Verificación

Pasaron [427 pruebas de Python](build/qa241/python.log) y [cuatro pruebas nativas en Android x86_64](build/qa241/native-android.json) sobre combos, habilidades de apoyo y habilidades ofensivas. Se utilizó Android 14 en emulador con GPU del equipo. Queda pendiente probar el rendimiento y el contacto en un teléfono físico ARM64.

## Combate con el servidor local

A 800 × 450, el [primer intento](build/qa241/battle1.json) y la [repetición](build/qa241/battle2.json) registraron un inicio, un fotograma dibujado de ataque, cero ataques enviados y 100 % de vida en el objetivo. No se confirmó daño. En la segunda sesión hubo una pausa de 13,6 s entre las dos últimas lecturas de ADB. El informe final de ese intento indica un error al retirar el acceso temporal. La [recuperación](build/qa241/recovery.json) confirmó la retirada del acceso y la eliminación de ambas cuentas, personajes e índices.

La [primera visita al enemigo](build/qa241/enemy.json) tuvo una mediana de 276,7 ms entre fotogramas en 119 intervalos. La interfaz y los efectos finales ocuparon 66,5 ms de mediana, las sombras 64,0 ms y el agua 51,1 ms. Es una escena diferente de la caminata del hito 240. Los tiempos de ADB miden observaciones del estado, no la duración de la animación.

El próximo diagnóstico es registrar el tiempo de animación, la velocidad aplicada y el motivo de salida de SwordCombo::Tick en cada golpe de prueba. Esto permitirá distinguir entre un contacto tardío y una pérdida de elegibilidad antes de seguir optimizando el dibujo.

## Acceso

Pasaron la [prueba de acceso, botones, Atrás y reanudación](build/qa241/smoke.json) y la [medición del teclado](build/qa241/pan.json) a 1280 × 720. Quedaron 56 píxeles de separación en la [captura del teclado](build/qa241/teclado.png).
