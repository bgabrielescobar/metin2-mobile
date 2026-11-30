# Hito 197 · Catálogos del mapa en segundo plano

En Android 1.0.157, el trabajo que prepara el mapa también valida el catálogo de habitantes, sus animaciones, los nombres y niveles de los objetivos, las esferas de defensa de monstruos y jugadores y los modelos de botín. La selección de habitantes por mapa y las comprobaciones de integridad conservan los datos del port de PC.

Al llegar a la etapa de habitantes, el hilo gráfico configura la luz y publica los catálogos ya validados. Los modelos que deben estar listos antes de entrar siguen subiéndose por bloques. Si se cancela la entrada, los catálogos preparados se descartan junto con la carga del mapa.

Los catálogos antiguos siguen decodificando los archivos de animación para calcular sus límites y duraciones. Ese cálculo pasa al trabajo en segundo plano. La recuperación gráfica de un mapa publicado conserva su carga habitual. La versión queda en código, con la compilación y la prueba en Samsung pendientes. La última entrega firmada documentada es la 1.0.136.
