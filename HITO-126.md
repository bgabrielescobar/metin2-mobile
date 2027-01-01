# Hito 126 · Siguiente objetivo a la vista

**Siguiente** recorre por distancia los enemigos y Metin cercanos cuyos modelos están en cámara y tienen una línea de visión despejada. Si el objetivo seleccionado queda fuera de cámara, el botón elige al candidato a la vista más cercano. Si no hay otro candidato, aparece «No hay otro enemigo a la vista» y la selección se mantiene.

El control táctil de objetivos, Tab y Y del mando siguen recorriendo los objetivos cercanos.

La prueba local usó la proyección y las colisiones del cliente para comprobar los enemigos tras una pared, fuera de cámara, sin modelo visible y a la vista. También verificó el orden, el retorno al primer objetivo y el atajo por cercanía. Pasaron 421 pruebas de Python y una quedó omitida. Se verificaron la versión, la firma, el SHA-256 y las bibliotecas ARM64 y x86-64 del APK. La prueba en el Samsung queda pendiente.

[APK de Android 1.0.26](entregas/Metin2-Base-Android.apk)
