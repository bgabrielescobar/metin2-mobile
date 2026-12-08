# Hito 225 · Vuelo e impacto de Nube tóxica

Android 1.0.185 reproduce el proyectil de Nube tóxica desde el lanzamiento hasta el impacto, tanto para el Ninja local como para otros jugadores visibles. El origen combina la posición de la cabeza con el desplazamiento del evento de vuelo del modelo y el grado correspondientes.

Los archivos beam de PC definen un proyectil dirigido con aceleración de 9.000 unidades por segundo al cuadrado y velocidad inicial de 2.000 o 3.000 según el grado. La estela conserva el color, la anchura y los 0,15 segundos de recorrido de la fuente. Las partículas desprendidas conservan su posición de emisión. La explosión toma sus emisores de beam_blow y de sus variantes por grado. La comparación visual en el teléfono queda pendiente.
