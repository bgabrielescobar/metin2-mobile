# Android 0.75.0 — Proyectil de otros guerreros

Android reconoce el lanzamiento básico de Golpe de espada de otro guerrero o guerrera. El cliente enlaza la notificación de movimiento con la mira que envía el servidor y usa la posición y la orientación del lanzador para situar el proyectil. La estela sigue el vuelo y la ráfaga aparece donde llega. El servidor resuelve el daño y el derribo.

Los avisos de mira sin un lanzamiento reciente se descartan. Si el objetivo deja de estar disponible, el vuelo conserva su última posición conocida. Los identificadores reutilizados se tratan como actores nuevos. El efecto remoto cubre el grado básico y se puede dibujar desde la posición del lanzador mientras sigue pendiente la representación de su modelo y su animación.

## Verificación

La prueba con conexión cifrada local cubre la asociación de lanzador y objetivo, el alcance, la separación del disparo local, las miras de otras clases y la reutilización del identificador del lanzador. Pasaron los 72 contratos C++ y 421 pruebas Python, con una omitida. Queda probar la vista desde dos clientes en una partida LAN.

[APK firmado](entregas/Metin2-Base-Android.apk)
