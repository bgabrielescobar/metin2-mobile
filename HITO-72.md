# Android 0.72.0 — Audio, avance del ataque y HUD superior

- El APK incluye cinco pistas del cliente de PC para el acceso, la selección y los mapas disponibles. En partida, el cliente lee la pista y el volumen del servidor. La música se reproduce en bucle y el audio se pausa al pasar a segundo plano.
- Los cuatro golpes con espada o arma de dos manos del guerrero y la guerrera reproducen sus voces y efectos en los tiempos de los guiones de PC. Se incorporó el impacto del ataque normal y el audio de las seis habilidades que faltaban.
- Cada golpe avanza hacia donde mira el personaje, incluso al aire. La distancia viene de los archivos de animación de PC. Android suaviza el avance hasta el impacto y lo limita por el terreno, las estructuras y el contacto con enemigos. La posición alcanzada se envía al servidor antes de resolver el golpe.
- El nivel, la vida, el maná, la resistencia y la EXP se dibujan en la esquina superior izquierda del área segura de Android.

## Verificación

Los contratos del cliente comprueban la lectura de música y volumen, el envío de la posición antes de un impacto y la continuidad del combo al cambiar de dirección. El contrato del HUD verifica su anclaje superior en seis tamaños de pantalla.

En el Samsung SM-S731B, Android confirmó la reproducción de música en acceso y Shinsoo. SoundPool registró los efectos del combo. El volumen multimedia del teléfono estaba silenciado, por lo que la comprobación del audio se hizo mediante el diagnóstico de Android. El HUD se dibujó a 25 px del borde superior, dentro del área segura. Al mantener pulsado el botón de ataque, el juego envió seis golpes, dibujó las cuatro etapas del combo y desplazó al personaje 683 unidades en total.

Pasaron los 72 contratos C++ y 421 pruebas Python, con una omitida. Compilaron PC y Android para ARM64 y x86_64. Se cotejaron los vectores de las 16 animaciones de ataque con los de PC y se verificaron la firma, el SHA-256, los dos binarios y las 55 pistas y muestras de audio del APK.

[APK firmado](entregas/Metin2-Base-Android.apk) · [SHA-256](entregas/Metin2-Base-Android.apk.sha256)
