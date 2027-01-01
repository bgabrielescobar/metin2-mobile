# Hito 360 · Monte Trueno en POCO M5

**99 % estimado (+0)**. Jade 1.0.310, 2408 × 1080, 72,57 segundos de acceso temporal. No se hizo una sesión prolongada.

La [ventana inicial](build/qa360a/route-302-10104/idle.json) registró 59,43 FPS pero incluyó la muerte del personaje, de 760 a 0 puntos. En la [segunda ventana](build/qa360a/route-302-10104/motion.json) el cuadro de muerte estaba abierto y los doce ángulos fueron idénticos. El dibujo avanzó de 1663 a 2872 y el contador de paquetes de 873 a 1139. El fallo DEVICE_CAMERA no demuestra una desconexión. Se descartan ambas ventanas como referencia de rendimiento jugable.

El monitor comprueba la vida, la muerte y la reaparición antes de medir y de girar. Diez pruebas locales aprobadas. Al reproducir los datos se detectó DEVICE_DEATH_DURING_TIMING. Se retiraron la regla de red y las cuentas de prueba. Falta repetir con el personaje vivo lejos de los enemigos y validar la estabilidad prolongada.
