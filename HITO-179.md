# Hito 179 · Carga de la armadura equipada en Android

Android 1.0.139 prepara la malla, reconstruye las poses de locomoción y combate, y decodifica las texturas de la armadura del personaje local en segundo plano. Los clips de combate se comparten como datos de solo lectura. La preparación usa la cola de modelos del mundo y se cancela al cambiar de apariencia, salir del mundo o liberar memoria en segundo plano.

El personaje conserva la armadura visible hasta que la candidata está lista. El reemplazo conserva la fase de la animación activa y sus transiciones compatibles. Las poses de arco de los Ninjas se leen en el mismo trabajo. El diagnóstico indica si la apariencia solicitada sigue pendiente y mide por separado la preparación y la subida.

La subida de esta armadura y la validación final del esqueleto de arco todavía ocupan un turno completo del hilo gráfico. La versión queda en código y la comprobación en Samsung está pendiente. La última entrega firmada documentada es la 1.0.136.
