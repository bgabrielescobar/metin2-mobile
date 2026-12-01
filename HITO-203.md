# Hito 203 · Precarga de celdas vecinas por bloques

La precarga de celdas vecinas en Android 1.0.163 comparte un límite de **2 MiB de transferencia por fotograma** entre terreno, minimapa, teselas, sombra fija y agua. Reutiliza la subida por bloques que se usa al entrar al mapa y al recuperarlo. El diagnóstico del mundo registra el pico de bytes enviados durante la precarga.

La ventana visible sigue activa hasta el cruce. Si cambia el cruce previsto, se liberan las celdas anticipadas. Si el personaje cruza antes de que termine la subida, el cliente conserva los recursos gráficos completos, descarta los parciales y termina de cargar lo que falta con los datos de CPU ya preparados. El cruce puede seguir usando una carga síncrona en ese caso.

La biblioteca ARM64 se compiló y enlazó con el NDK. Quedan pendientes el APK y la medición de los cruces en el Samsung.
