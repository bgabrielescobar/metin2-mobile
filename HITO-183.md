# Hito 183 · Preparación inicial del terreno en Android

Android 1.0.143 lee y valida en segundo plano las celdas originales de la ventana inicial, hasta nueve según la posición. El mismo trabajo prepara los datos de altura, atributos de paso, minimapas, materiales, cielo y niebla. Se conservan las comprobaciones del atlas y el presupuesto de memoria de la escena.

El hilo gráfico recibe la escena preparada si aún corresponde al personaje y a la posición de entrada. Una pausa, desconexión o cambio de destino cancela la preparación. El cliente sigue confirmando al servidor la entrada solo cuando el escenario y el personaje están listos. El diagnóstico registra por separado el tiempo de CPU de la preparación y el tiempo de instalación de la escena.

En este hito, las subidas de terreno y la carga de sombras, agua, edificios, árboles y actores todavía ocurren en el hilo gráfico. El cruce de celdas y la recuperación de terreno tras recrear la superficie siguen sus recorridos habituales. La versión queda en código, con la compilación y la comprobación en Samsung pendientes. La última entrega firmada documentada es la 1.0.136.
