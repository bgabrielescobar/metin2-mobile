# Hito 206 · Precarga progresiva de celdas vecinas

Android 1.0.166 entrega al hilo gráfico cada celda vecina en cuanto termina de leer y validar su terreno, sombra fija, tinte y agua. Esto permite solapar la subida a la GPU con la lectura de las siguientes celdas y mantiene el presupuesto de 2 MiB por turno de precarga.

Si el personaje alcanza el cruce previsto antes de terminar la lectura, el cliente conserva las celdas que ya recibió y lee solo las restantes. La ventana se publica junta tras validar todos sus recursos. El diagnóstico cuenta las celdas preparadas y los cruces que aprovecharon una lectura parcial.

Las celdas que todavía faltan se pueden leer y subir de forma síncrona durante el cruce.

La biblioteca ARM64 se compiló y enlazó con el NDK. Quedan pendientes el APK y la medición en el Samsung.
