# Hito 209 · Reutilización de GPU al cambiar de cruce

Android 1.0.169 conserva las reservas de GPU de terreno, minimapa, sombra fija y agua de las celdas que comparten el cruce anterior y el nuevo. Las celdas completas cuentan como listas y, si la subida en curso sigue siendo necesaria, se reanuda desde el último bloque transferido.

Las celdas ajenas al nuevo cruce liberan sus reservas. La precarga conserva el presupuesto de 2 MiB por fotograma y el diagnóstico cuenta las celdas completas reutilizadas en GPU. La ventana se activa al cruzar tras validar todos sus recursos.

La biblioteca ARM64 se compiló y enlazó con el NDK. Quedan pendientes el APK y la medición en el Samsung.
