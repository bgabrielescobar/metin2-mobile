# Hito 187 · Carga de árboles y colisiones en Android

Android 1.0.147 prepara las mallas, decodifica las texturas compartidas y construye el índice de colisiones de los árboles en segundo plano durante la entrada. Conserva las tablas de hojas, los niveles de detalle y los pesos de viento. El cargador puede cancelar la decodificación y la construcción del índice al abandonar la entrada.

La subida a la GPU comparte con los edificios un máximo de cuatro modelos por turno y un objetivo de 2 MiB. Un modelo que supera el objetivo ocupa su propio turno. Las ubicaciones y las colisiones se activan cuando termina la subida de todos los modelos de árbol.

La recuperación de un mapa ya publicado vuelve a preparar sus árboles de forma síncrona. La versión queda en código. La compilación y la comprobación en Samsung siguen pendientes. La última entrega firmada documentada es la 1.0.136.
