# Hito 188 · Carga de agua en Android

Android 1.0.148 prepara las 30 imágenes de la animación y la geometría de agua de las celdas iniciales en el trabajo de carga del mapa. Los datos conservan las alturas, la transparencia por profundidad y la distancia de niebla. Se comprueba que la ventana cabe en el presupuesto gráfico de 32 MiB.

La GPU recibe hasta ocho imágenes de la animación por turno y luego una celda de geometría por turno. El controlador reserva la textura completa al comienzo y genera sus niveles de detalle al terminar de subir las imágenes. Las imágenes preparadas y la geometría temporal se liberan después de su transferencia. El agua se activa cuando la ventana está completa, incluidas las celdas secas.

El cruce de celdas sigue cargando la geometría nueva de forma síncrona. La recuperación de un mapa ya publicado usa el mismo lector y completa sus turnos de agua de forma síncrona. La versión queda en código, con la compilación y la comprobación en Samsung pendientes. La última entrega firmada documentada es la 1.0.136.
