# Hito 239 · Tienda y combate en Android

APK 1.0.199, código 301 para arm64-v8a y x86_64. Se verificaron las firmas v2 y v3, el ZIP y la coincidencia de ambas bibliotecas, el catálogo y el paquete de iconos con sus originales locales. SHA-256 `b45ae373d58e1fb8667ecf0f6ede5c294bea015a4c688fae9f993471b092b33c`.

## Catálogo

La [primera visita](build/qa238/battle-first.json) al comerciante en 1.0.198 mostró 26 artículos y un icono ausente. La botella vacía 50901 carece de imagen propia y de entrada explícita en item_list. Se aplicó el criterio del cliente de PC de buscar el primer prototipo del mismo nombre interno. Para la botella se encontró la textura 27995. Se excluyen nombres genéricos como NoNAme. Las rutas explícitas y las imágenes propias tienen prioridad. Se comprobaron con el lector de PC las [13 referencias corregidas](build/qa238/icons.json). Los demás datos de los objetos permanecen iguales.

## Pruebas

Pasaron las [425 pruebas de Python](build/qa238/final-python.log) y cuatro [ejecutables nativos en Android 14 x86_64](build/qa238/native-android.json) de combos, habilidades de apoyo y ataques de área. Los ejecutables usan datos de prueba y se retiraron del emulador al finalizar.

El primer intento de combate en 1.0.198 terminó sin enviar un ataque tras la aproximación. En el segundo, un toque acabó en el suelo e inició una ruta. En ambos casos se retiraron las dos cuentas. La selección automática de coordenadas de prueba ahora evita actores muertos o en movimiento. El ensayo de combate sigue usando los controles táctiles normales, descarta el objetivo anterior tras equiparse y exige una nueva confirmación de vida del servidor antes de pulsar el botón de ataque.

## Resultado de la prueba con servidor local

En Android 14 x86_64 a 800 × 450 se comprobó la llegada al comerciante, el catálogo recibido, la navegación, el cierre sin compras y la posición al reconectar. El catálogo pasó de 13 a 14 iconos distintos para 26 artículos y de uno a cero iconos ausentes. [Antes](build/qa238/npc-catalogo.png) y [después](build/qa238/catalogo-239.png).

**Combate pendiente.** Tanto con la [GPU del equipo](build/qa238/battle-host-239.json) como con [SwiftShader](build/qa238/battle-software-239.json), el personaje equipó los objetos 15 y 11205 y el cliente inició el ataque. Solo se dibujó un fotograma del golpe. No se encoló ni envió el ataque y no llegó daño. Se confirmó la retirada de las dos cuentas, los personajes y el acceso temporal en ambas pruebas.

Con SwiftShader, los [16 intervalos de presentación de SurfaceFlinger](build/qa238/combat-frames-ms.json) medidos alrededor del ataque fueron de 1081,9 a 1596,2 ms. El primer golpe del guerrero con espada de una mano admite contacto entre 192,3 y 392,3 ms de animación según SwordCombo.h. Los intervalos observados son compatibles con perder la ventana completa, aunque la medición no identifica por sí sola el coste dominante. Se mantuvo el rechazo de contactos tardíos.

El siguiente diagnóstico consiste en medir por separado la actualización del juego, el dibujo del terreno, los actores, las sombras y la presentación de cada fotograma. También queda repetir el combate en ARM64 físico. Los tiempos del emulador no se extrapolan al teléfono.

La primera prueba de acceso a 1280 × 720 registró un tiempo de espera agotado al salir y reabrir inmediatamente. La [repetición desde arranque limpio](build/qa238/login-239.json) pasó con el mismo APK. El fallo intermitente queda abierto. Se midieron 55 píxeles de separación [con el teclado abierto](build/qa238/teclado-239.png). Se cerró el servidor tras verificar la limpieza de las cuentas.
