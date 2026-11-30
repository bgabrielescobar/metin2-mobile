# Hito 191 · Subida anticipada de celdas vecinas en Android

Android 1.0.151 sube a la GPU una celda vecina por turno con su terreno, agua y sombra fija. Comparte los turnos con los modelos de actores y cuenta los recursos anticipados dentro de los presupuestos gráficos existentes. La ventana visible conserva sus celdas hasta el cruce.

Cuando la ventana real coincide con la prevista, el cliente incorpora las celdas ya subidas. Si el cruce se adelanta, completa la subida de las que faltan. Si falla la precarga gráfica, conserva los datos preparados en CPU para el cruce habitual. Un cambio de destino, un cambio de mapa o la pérdida del contexto gráfico descartan el lote pendiente.

El diagnóstico registra cuántos cruces encontraron toda su ventana nueva en la GPU. Cada turno todavía transfiere una celda completa. La versión queda en código, con la compilación y la comprobación en Samsung pendientes. La última entrega firmada documentada es la 1.0.136.
