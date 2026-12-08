# Hito 221 · Efectos de Ataque rápido del Ninja

Android 1.0.181 incorpora los tres efectos originales al lanzar Ataque rápido y al observar el lanzamiento de otro Ninja. La conversión lee las referencias MSE, las texturas y los tiempos de cada MSA para los cuatro grados de ambos modelos del Ninja.

Las partículas de salida y reaparición conservan la posición del emisor en el instante en que nacen. El efecto del golpe tiene un origen independiente delante del Ninja. En el tercer grado los modelos de PC activan el golpe visual en instantes distintos (0,496350 y 0,503846 segundos). El renderizador dibuja las partículas de tres caras con los mismos ángulos del cliente de PC: 0°, −60° y +60°.

Queda pendiente la comparación visual en el teléfono, incluida la sincronización de la posición de otros jugadores.
