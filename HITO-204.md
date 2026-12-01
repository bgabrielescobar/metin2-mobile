# Hito 204 · Reutilización de precargas parciales al cruzar

Al alcanzar el cruce previsto, Android 1.0.164 reanuda la subida parcial de terreno o agua en la misma reserva de GPU. Conserva los vértices, índices, filas del minimapa y teselas ya transferidos. La sombra fija y las demás partes pendientes se completan con los datos que ya preparó el trabajo de precarga.

La ventana se publica junta tras validar terreno, agua y tintes. Si el cruce cambia o falla la preparación, se descartan las reservas que no correspondan a la ventana visible. El diagnóstico suma los bytes reutilizados en los cruces que se completaron.

La precarga conserva su límite de 2 MiB por fotograma. Si el personaje llega antes de que termine, la parte pendiente aún se completa de forma síncrona en el cruce.

La biblioteca ARM64 se compiló y enlazó con el NDK. Quedan pendientes el APK y la medición de los cruces en el Samsung.
