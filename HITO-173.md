# Hito 173 · Salida de proyectiles desde la mano

**Flecha de fuego** sale desde la mano del arco. **Golpe oscuro**, **Talismán volador** y **Tiro relámpago** parten de la mano de lanzamiento. Android combina la pose de la mano con la inclinación y orientación del personaje. Tras el lanzamiento, ese punto queda fijo aunque el personaje avance o gire.

Se usa el origen del cuerpo mientras la pose de la mano no está disponible. Las pruebas cubren la selección de mano, la conversión de la pose a coordenadas del mundo y la conservación de la orientación al girar después del disparo. Queda pendiente la prueba visual con dos jugadores en el Samsung.

[APK de Android 1.0.73](entregas/Metin2-Base-Android.apk)
