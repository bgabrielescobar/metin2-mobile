# Hito 181 · Memoria y recuperación de armadura en Android

Android 1.0.141 libera la geometría, cada textura decodificada y las poses de cada animación al terminar su transferencia. Conserva los tiempos de locomoción, los límites del cuerpo y la identidad de la última apariencia publicada. Las animaciones de arco de los Ninjas conservan su esqueleto local para deformar el cuerpo durante el juego.

Cuando Android recrea el contexto gráfico durante una partida, el escenario puede dibujarse mientras el personaje se reconstruye en segundo plano. La última armadura publicada se vuelve a subir por bloques con el mismo límite de 2 MiB por turno. Una vez visible el personaje, el cliente aplica el equipo actual del inventario si cambió durante la recuperación. El diagnóstico registra el estado de recuperación y cuántas veces terminó correctamente.

Reconstruir las poses al recuperar el contexto reduce la memoria de CPU durante la partida y agrega tiempo hasta que reaparece el personaje. La carga inicial del cuerpo base sigue usando su recorrido habitual. La versión queda en código, con la compilación y la comprobación en Samsung pendientes. La última entrega firmada documentada es la 1.0.136.
