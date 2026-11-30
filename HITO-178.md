# Hito 178 · Carga del arma equipada en Android

Android 1.0.138 prepara en segundo plano la malla y las texturas del arma equipada por el personaje local. Comparte el lector con las armas de jugadores remotos y el turno de subida con los modelos del mundo. Las transferencias grandes entran en el presupuesto de 2 MiB por turno.

El inventario determina qué arma está equipada y qué animaciones de combate corresponden. Mientras llegan los recursos gráficos, el cuerpo puede seguir animándose. Al cambiar de arma, solo se publica el modelo correspondiente al equipo actual. Las variantes que comparten malla pueden reutilizarla. Cuando el modelo está listo, el cuerpo y la sombra usan las mismas posiciones de las manos.

La versión queda en código. La compilación y la comprobación del cambio rápido de arma, las armas de dos manos, la sombra y las transiciones en el Samsung quedan pendientes. La última entrega firmada documentada es la 1.0.136.
