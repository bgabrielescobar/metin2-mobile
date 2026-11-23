# Hito 100 · Guía visual de rutas de misión

En **Personaje → Misiones → Objetivos**, toca **Ir al objetivo**. Un anillo dorado en el terreno marca el siguiente punto de paso visible desde la cámara. El anillo cambia de posición a medida que avanzas y el HUD sigue mostrando los metros estimados que faltan. Pulsa **Detener** para cancelar la ruta.

El anillo sigue la altura del terreno y se oculta fuera de cámara, detrás de estructuras o árboles que bloquean la vista, mientras se calcula un desvío y al cambiar de mapa. Al recibir el siguiente tramo, aparece en su primer punto de paso visible.

La versión **1.0.0** cierra el hito 100 de la base Android. Quedan por ampliar las habilidades de otras clases, las monturas y la cobertura de mapas y portales. La ruta automática por portal está disponible entre Shinsoo y Jayang.

La prueba local comprobó el avance del anillo, su posición al cambiar la celda de terreno, la ocultación fuera de cámara y por obstáculos, el reemplazo por un desvío y el cruce de portal. También comprobó que el marcador de las rutas por toque conserva su color. Pasaron seis pruebas del núcleo y 421 de Python con una omitida. Se verificaron la firma, la versión, el SHA-256 y las bibliotecas ARM64 y x86-64. Queda pendiente la prueba visual en Samsung.

[APK de Android 1.0.0](entregas/Metin2-Base-Android.apk)
