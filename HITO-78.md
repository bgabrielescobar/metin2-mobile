# Hito 78 — Combate, experiencia y ajustes en Android

**Android 0.78.0 · versión de compilación 80**

- Los golpes confirmados por el servidor muestran cifras flotantes de mayor tamaño y duración. Los críticos destacan en dorado y son aproximadamente un 42 % más grandes que el daño normal.
- Cada evento de EXP dirigido al jugador lanza cinco bolitas desde el mob hacia el personaje. El HUD conserva las cuatro esferas de progreso y su porcentaje. La animación de vuelo usa el evento del servidor y no muestra una cifra de ganancia.
- **Ajustes** abre el control de tamaño del HUD entre 70 % y 150 % y guarda el porcentaje localmente. Incluye el cambio entre Caminar y Correr y el acceso **Volver** al menú de partida. Correr es el modo inicial, y el joystick respeta el modo que se elija durante la partida.
- El combo normal admite un margen de contacto en el borde del arco frontal y un poco más de alcance. Al atacar sin dirigir el joystick, el personaje se orienta hacia un mob cercano seleccionado que esté delante. El servidor sigue resolviendo el golpe y el daño.
- Los cuatro canales del servidor local se reiniciaron de forma ordenada y ejecutan la compilación que envía daño para los ataques sin selección.

Pasaron los 72 contratos nativos, incluidos los de daño normal y crítico, recepción del efecto de EXP y golpes en el borde del arco frontal. También se verificaron las bibliotecas para ARM64 y x86-64 y la firma del APK.

En el Samsung se verificó el APK instalado por SHA-256, el arranque, la entrada al mapa, el cambio de tamaño del HUD y el guardado del porcentaje. La prueba recorrió el mapa en modo Caminar y usó **Volver** desde Ajustes.

[APK firmado](entregas/Metin2-Base-Android.apk)
