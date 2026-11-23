# Android 0.74.0 — Estela e impacto de Golpe de espada

La estela azul se estrecha a lo largo del recorrido reciente del proyectil. Usa el color, el ancho y la duración de 0,15 segundos definidos en PC. Al llegar al objetivo aparece la ráfaga de cinco emisores. El servidor sigue resolviendo el daño y el derribo.

Android reproduce estos efectos para el lanzamiento del personaje local. Los emisores reutilizan las texturas y las curvas de PC. La rotación de los carteles y la mezcla de color se adaptan a las funciones disponibles del renderizador.

## Verificación

SwiftShader dibujó la carga, la estela y el impacto para el guerrero y la guerrera. La prueba comprobó la posición del impacto, que el vencimiento del proyectil no dispare una ráfaga y que se restaure el estado gráfico. Compilaron ARM64 y x86_64. Pasaron 421 pruebas Python y una quedó omitida. Queda probar la habilidad en una partida en el Samsung.

[APK firmado](entregas/Metin2-Base-Android.apk) · [Hito 73](HITO-73.md)
