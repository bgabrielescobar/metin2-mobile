# Hito 194 · Precarga guiada por rutas en Android

Android 1.0.154 recorre hasta 3 000 unidades por los tramos de la ruta activa para elegir el primer límite de celda que cruzará el personaje. La predicción incluye los giros y usa el mismo redondeo de posiciones que el movimiento. Con el joystick, la precarga usa el rumbo del desplazamiento.

La solicitud entra en la cola de preparación de modelos del mundo. El cliente conserva el límite de dos preparaciones simultáneas y descarta el destino anticipado al detectar otro cruce. El diagnóstico indica cuántos trabajos se iniciaron siguiendo una ruta. Si la precarga llega tarde, el cruce conserva la carga habitual y sus validaciones.

La versión queda en código. La compilación y la comprobación de rutas y cruces diagonales en Samsung siguen pendientes. La última entrega firmada documentada es la 1.0.136.
