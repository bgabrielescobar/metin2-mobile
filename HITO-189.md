# Hito 189 · Carga de sombras fijas en Android

Android 1.0.149 prepara en segundo plano las texturas de sombra fija de las celdas iniciales, las luces de escenario y personaje, y los mapas de tinte que se aplican a los actores. Comparte los lectores con la recuperación gráfica y el cruce de celdas.

La sombra fija se sube junto con la geometría, el minimapa y las teselas de su celda. Su textura cuenta dentro del presupuesto gráfico del terreno y se libera de CPU al transferirla. El terreno inicial se publica con su iluminación cuando todas las celdas y sus sombras están listas.

Las sombras dinámicas, la carga de celdas vecinas y la recuperación de un mapa publicado siguen usando sus recorridos habituales. La versión queda en código, con la compilación y la comprobación en Samsung pendientes. La última entrega firmada documentada es la 1.0.136.
