# Hito 184 · Subida del terreno inicial por celda

Android 1.0.144 separa la creación del programa gráfico, la subida de cada celda y la instalación final del escenario. Transfiere la malla, los índices, el minimapa y las teselas de una celda por fotograma. La escena candidata respeta el presupuesto gráfico de 64 MiB y se publica al completar todas las celdas.

Un cambio de destino, una pausa o la pérdida del contexto gráfico descartan la candidata. La entrada al mundo se confirma después de publicar el terreno, terminar los recursos del mapa y preparar el personaje. El diagnóstico registra el avance por celdas y el tiempo máximo de un turno de subida.

Cada celda se transfiere completa en su turno. Los materiales, las sombras, el agua, los edificios y los árboles todavía se instalan juntos después de la subida. Los cruces de celda y la recuperación de un mapa ya publicado siguen su ruta síncrona. La versión queda en código, con la compilación y la prueba en Samsung pendientes. La última entrega firmada documentada es la 1.0.136.
