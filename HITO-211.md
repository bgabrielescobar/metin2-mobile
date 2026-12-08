# Hito 211 · Cruce con terreno y agua ya cargados

Android **1.0.171** evita guardar y restaurar el estado de OpenGL ES al preparar una ventana de terreno o agua cuyos recursos ya están en la GPU. Cada vista guarda el estado una vez si debe completar una carga parcial, cancelarla o incorporar una celda. La comprobación del mapa y del presupuesto final de agua sigue ejecutándose antes de publicar la ventana.
