# Hito 202 · Terreno y agua por bloques de GPU

Android 1.0.162 reparte las transferencias del terreno y del agua durante la entrada al mapa y su recuperación gráfica. Comparte el presupuesto de **2 MiB por fotograma** con el mecanismo que ya usan los edificios y árboles.

- Las celdas de terreno suben vértices, índices, filas del minimapa, teselas y sombra fija en el orden previsto por el cargador. Una celda cuenta como cargada cuando todos esos recursos están listos.
- El agua transfiere su geometría por bloques y genera los mipmaps de sus 30 capas de animación en un turno propio. Se mantienen las alturas, la transparencia y el filtrado.
- El registro del mundo distingue los picos de transferencia del terreno, el agua y los modelos de edificios y árboles. Si se cancela la carga, se liberan las reservas parciales.

El límite contabiliza los datos enviados a la GPU. La reserva de memoria y la generación de mipmaps tienen un coste propio. El camino de cruce entre celdas mantiene su mecanismo de precarga.

La biblioteca nativa ARM64 se compiló y enlazó con el NDK. Quedan pendientes el APK y la medición en el Samsung.
