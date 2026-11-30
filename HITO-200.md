# Hito 200 · Recuperación gráfica del mapa por etapas

Android 1.0.160 conserva la ventana de terreno que estaba abierta cuando se recrea el contexto gráfico con la sesión activa. El trabajo en segundo plano lee materiales, iluminación, sombras, cielo, edificios, árboles y agua. El hilo gráfico reutiliza las etapas de entrada al mapa para reconstruir esos recursos a lo largo de varios fotogramas.

La pantalla de recuperación se mantiene hasta que todas las capas del mapa terminan. La posición del personaje y los catálogos activos se conservan. Los modelos de personajes y habitantes continúan con sus flujos de recuperación. Un cambio de mapa o una salida descartan el trabajo anterior.

La compilación y la prueba en Samsung quedan pendientes. La última entrega firmada documentada es la 1.0.136.
