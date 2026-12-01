# Hito 208 · Reutilización al cambiar el cruce previsto

Si cambia el cruce previsto dentro de la misma ventana, Android 1.0.168 conserva las celdas de CPU que sirven para ambos destinos. Con cada celda se reutilizan su terreno, sombra fija, tinte de actores y geometría de agua. El nuevo trabajo lee las celdas que falten con el presupuesto restante de memoria.

Las celdas conservadas pueden empezar a subirse mientras se cancela la lectura anterior. Un resultado cancelado o de otra revisión se descarta. El diagnóstico cuenta las celdas conservadas al cambiar la predicción.

Al cambiar el destino previsto se descartan las reservas gráficas de la precarga anterior. La reutilización de este hito se aplica a los recursos ya preparados en CPU.

La biblioteca ARM64 se compiló y enlazó con el NDK. Quedan pendientes el APK y la medición en el Samsung.
