# Hito 212 · Dibujo de agua visible en Android

Android **1.0.172** omite la preparación de OpenGL ES en los fotogramas sin parches de agua visibles. Cuando hay agua en pantalla, el renderizador reutiliza la lista de dibujo y evita volver a enlazar la misma malla entre parches consecutivos.

La lista se reconstruye para la cámara actual. Los parches se ordenan por distancia y los empates conservan el orden de recorrido. Los fotogramas sin agua visible siguen contando en las estadísticas.
