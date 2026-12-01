# Hito 210 · Activación de celdas ya validadas

Android 1.0.170 registra la revisión y el mapa de cada celda que el trabajo de precarga ya validó. Al cruzar, la escena comprueba esa identidad y el presupuesto de memoria. Si la subida a la GPU también terminó, el cruce evita un segundo recorrido de los vértices e índices. Las celdas que se leen durante el cruce siguen pasando la validación completa. La ventana se activa después de comprobar terreno, sombras y agua.

Los desplazamientos que permanecen dentro de la misma celda resuelven la comprobación de ventana con sus coordenadas. La precarga sigue recogiendo resultados por fotograma y al cruzar. Si quedan recursos pendientes, el cruce todavía puede completarlos de forma síncrona.

La biblioteca ARM64 se compiló y enlazó con el NDK. Quedan pendientes el APK y la medición en el Samsung.
