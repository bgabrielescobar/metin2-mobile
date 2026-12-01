# Hito 207 · Precarga según la velocidad

Android 1.0.167 calcula la distancia de precarga a partir de la velocidad del personaje. A las 3 000 unidades base suma el desplazamiento estimado de cuatro segundos, hasta un total de 8 000 unidades. El cálculo usa la marcha, el atributo de velocidad del servidor y la inclinación del joystick cuando corresponde.

La predicción sigue la ruta o el rumbo del personaje hasta el primer borde. Al reducir la velocidad, se reutiliza la precarga en curso si la trayectoria sigue apuntando al mismo cruce. El diagnóstico registra la distancia con la que arrancó cada precarga activa.

La biblioteca ARM64 se compiló y enlazó con el NDK. Quedan pendientes el APK y la medición en el Samsung.
