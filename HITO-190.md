# Hito 190 · Precarga de celdas vecinas en Android

Android 1.0.150 anticipa la siguiente celda según la posición y el rumbo del personaje. Lee en segundo plano las celdas que faltan en la ventana siguiente, junto con la geometría de agua, las sombras fijas y el tinte de los actores. Conserva las celdas compartidas con la ventana actual.

Cuando el personaje cruza, el cliente usa los datos preparados si coinciden con el mapa, la revisión y el destino reales. El paso sigue sujeto a las mismas validaciones de terreno y colisión. Los destinos distintos y las llegadas antes de terminar la precarga usan la carga habitual. El diagnóstico registra los trabajos iniciados y los cruces que reutilizan una precarga.

La subida de las celdas nuevas a la GPU todavía ocurre al cruzar. La versión queda en código, con la compilación y la comprobación en Samsung pendientes. La última entrega firmada documentada es la 1.0.136.
