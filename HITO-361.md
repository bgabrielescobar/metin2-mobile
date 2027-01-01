# Hito 361 · Monte Trueno en el POCO M5

**99 % estimado (+0)**. La prueba de cámara pasó. La salida automática posterior quedó sin confirmar.

Se situó al personaje temporal directamente en el lado oeste del mapa 304, coordenadas globales 1135800, 1652300. Se eligió una zona transitable alejada de los grupos habituales, sin alterar los enemigos ni la vida. No se recorrió a pie la distancia desde la entrada anterior.

- Jade 1.0.310 a 2408 × 1080. Ventana de red de 73,18 segundos. Regla temporal retirada.
- [Doce giros alternados](build/qa361a/thunder-west/motion.json) de más de 90 grados cada uno, 59,84 FPS en 21,96 s, percentil 95 de 16,75 ms e intervalo máximo de 33,54 ms.
- [Reposo](build/qa361a/thunder-west/idle.json) a 59,03 FPS en 6,23 s. [Estado final](build/qa361a/thunder-west/final.json) con conexión activa, terreno cargado y 760 puntos de vida.
- El cierre por menú posterior devolvió PORTAL_SETTINGS_NOT_OPEN. No se confirmó la apertura de Ajustes. La ejecución completa quedó marcada con error aunque las medidas de cámara ya se habían guardado. Se retiraron las cuentas y el acceso temporal de pruebas.

Pendiente reproducir la salida y validar la estabilidad prolongada. Esta medición rápida no permite evaluar fugas de memoria.
