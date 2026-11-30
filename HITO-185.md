# Hito 185 · Instalación del mapa por etapas

Android 1.0.145 instala un grupo de recursos del mapa por fotograma después de subir las celdas. Los materiales, el cielo y la niebla tienen un turno. Las sombras de terreno, las de actores y las dinámicas tienen turnos separados. Después se instalan los edificios con sus colisiones, los árboles con sus colisiones, el agua y los actores.

El cliente conserva la pantalla de carga hasta completar el mapa y preparar el personaje. Si cambia el destino, se pierde la conexión o se cancela la entrada, libera los recursos instalados durante esa carga parcial. El diagnóstico registra la etapa activa y el tiempo máximo de instalación por turno.

Cada etapa todavía instala su grupo completo en el hilo gráfico, por lo que edificios o árboles pueden ocupar un fotograma largo. La versión queda en código, con la compilación y la comprobación en Samsung pendientes. La última entrega firmada documentada es la 1.0.136.
