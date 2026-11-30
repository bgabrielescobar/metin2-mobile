# Hito 193 · Lectura del atlas y configuración del terreno

Android 1.0.153 valida el atlas y la configuración al resolver el mapa. Las celdas iniciales, los cruces y la precarga reutilizan ese resultado. Se conservan las comprobaciones de límites y de coordenadas ambiguas en regiones solapadas. Al cambiar de mapa, el cliente resuelve su atlas y configuración de nuevo.

La ventana de terreno reutiliza las celdas que ya estaban validadas. Las celdas nuevas siguen leyendo sus alturas, atributos de paso, teselas y minimapas, y la precarga debe corresponder al mismo mapa y revisión antes de publicarse.

La versión queda en código. La compilación y la medición de tiempos en Samsung siguen pendientes. La última entrega firmada documentada es la 1.0.136.
