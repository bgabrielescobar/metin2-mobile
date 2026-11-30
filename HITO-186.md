# Hito 186 · Carga de edificios y colisiones en Android

Android 1.0.146 prepara las mallas y decodifica las texturas originales de los edificios en el trabajo de carga del mapa. También construye allí el índice de colisiones y comprueba que corresponde al catálogo de edificios. Las mallas que usan la misma textura comparten una única copia.

Durante la entrada, cada turno gráfico admite hasta cuatro modelos con un objetivo de 2 MiB de datos por turno. Si un modelo y sus texturas superan ese tamaño juntos, se suben en un turno propio. El modelo de CPU y las texturas subidas se liberan al terminar su transferencia. Las ubicaciones y las colisiones entran en servicio juntas después de subir todos los modelos.

La recuperación de un mapa ya publicado usa el mismo lector de edificios de forma síncrona. Los árboles siguen su etapa habitual. La versión queda en código, con la compilación y la comprobación en Samsung pendientes. La última entrega firmada documentada es la 1.0.136.
