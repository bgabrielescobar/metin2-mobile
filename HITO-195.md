# Hito 195 · Subida de materiales del terreno por capas

Android 1.0.155 reserva la textura del terreno en un turno, transfiere hasta ocho capas por turno y genera sus mipmaps en un turno aparte. Cada lote de transferencia contiene hasta 2 MiB de píxeles. Se mantienen el orden de las capas, sus coordenadas UV y el filtrado del terreno.

El cliente libera los píxeles de CPU tras cada transferencia y activa la textura cuando todas las capas y sus mipmaps están disponibles. Si se cancela la entrada o falla la subida, descarta la textura pendiente. La etapa de cielo y niebla se ejecuta después de publicar los materiales.

La generación de mipmaps todavía se ejecuta completa en su turno. La recuperación de un mapa ya publicado reutiliza la misma carga de materiales de forma síncrona. La versión queda en código. La compilación y la medición en Samsung siguen pendientes. La última entrega firmada documentada es la 1.0.136.
