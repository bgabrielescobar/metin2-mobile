# Hito 182 · Carga inicial del personaje en Android

Android 1.0.142 lee y valida en segundo plano el cuerpo base, las texturas, los tiempos de locomoción y las pistas de combate y de sujeción del arma. El cuerpo se transfiere a la GPU por bloques de hasta 2 MiB por turno y se publica antes de enviar al servidor la confirmación de entrada al mundo.

El mismo cargador reconstruye el cuerpo base si Android recrea la superficie antes de que el personaje tenga una armadura visible. Al cambiar de mapa o desconectarse durante la entrada se descarta el trabajo pendiente. Los errores de preparación del personaje se reflejan en el diagnóstico y permiten salir de la pantalla de carga.

El terreno, los objetos del mapa y sus catálogos aún siguen sus rutas de carga habituales. La versión queda en código. La compilación y las comprobaciones de entrada, traslado y recuperación de superficie en Samsung quedan pendientes. La última entrega firmada documentada es la 1.0.136.
