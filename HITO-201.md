# Hito 201 · Edificios y árboles por bloques de GPU

Android 1.0.161 reparte las transferencias de edificios y árboles durante la entrada a un mapa y al reconstruirlo tras recrear el contexto gráfico. Antes, una sola malla con sus texturas podía superar el objetivo de 2 MiB del turno.

- Los píxeles de las texturas compartidas se suben por filas. Se conservan sus mipmaps, filtros y modos de repetición.
- Los vértices y los índices se transfieren por bloques al mismo presupuesto de 2 MiB por fotograma. El registro del mundo muestra el pico de bytes transferidos en este paso.
- El trabajo de CPU prepara las posiciones y los límites visibles, incluidas las matrices de los edificios. Las posiciones y las colisiones se publican después de completar los modelos.
- Se mantienen la transparencia y la oclusión de edificios, las tablas de hojas, el viento y los niveles de detalle de árboles. Al cancelar la entrada se descartan los recursos parciales con la vista candidata.

El límite cuenta los datos enviados desde CPU. La reserva de buffers y la generación de mipmaps siguen siendo operaciones del controlador y pueden tener coste adicional.

La biblioteca nativa ARM64 se compiló y enlazó con el NDK. Quedan pendientes el APK, la validación en el Samsung y la medición de los tiempos de fotograma.

[Resumen de los hitos 151–200](RESUMEN-HITOS-151-200.md).
