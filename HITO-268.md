# Hito 268 · Dos jinetes en el mapa

[APK 1.0.227](build/qa268/1.0.227.apk) · Código 329 · [Firma](build/qa268/apk-verify.log) · [Paquete](build/qa268/package.txt) · [Avance estimado](AVANCE-PORT.md) **73 %**.

SHA-256 `d43dd7b4ad6b736a7f3b8b805c8bb21fce95affc08738569c7e9d23db29037cb`

## Cambios jugables

Los jugadores remotos ya aparecen sobre su caballo con la postura de jinete, el equipo de mano y las sombras correspondientes. El personaje local también recupera el equipo de mano al montar. Los caballos iniciales 20101 a 20103 bloquean el ataque básico cuerpo a cuerpo según la regla de PC. El APK incluye 24 pistas nuevas de manos, una por personaje y modo de desplazamiento.

## Comprobación en Android

[Dos jinetes](build/qa268/party-rider-pair.png) · [Tras la desconexión](build/qa268/party-rider-solo.png) · [Sesión](build/qa268/live2.json) · [Prueba reproducible](herramientas/rider_live_smoke.py)

Se usaron dos guerreros temporales con armadura 11205 y equipo de mano 15 en metin2_map_a1. El emulador x86_64 mostró al jinete local con caballo inicial y al remoto con caballo 20104. El registro contó 78 dibujos del jinete local y 68 del remoto, con 76 y 19 dibujos de equipo respectivamente. Los contadores se tomaron una vez cargados ambos modelos. No hubo fallos de carga de personaje o equipo remoto. El ataque básico figuraba desactivado para el jinete inicial.

Tras cerrar la segunda conexión dejó de aumentar el contador remoto mientras el personaje local siguió dibujándose. Se eliminaron ambas cuentas, personajes e índices temporales. Un intento anterior agotó el tiempo de espera de la base de datos antes de crear personajes. Se verificó la [ausencia de las dos cuentas](build/qa268/absence.txt) antes de repetir.

- [468 pruebas de regresión](build/qa268/regression.log) y [tres pruebas nativas](build/qa268/native.log) aprobadas.
- Se verificaron la firma, las dos bibliotecas nativas, los 8.026 archivos regionales y las 99 pistas de jinetes y sillas.
- Falta comprobar el movimiento simultáneo de los dos jinetes, las demás combinaciones de clase y montura y un dispositivo ARM64 físico.

## Combate montado en preparación

El [conversor](herramientas/mounted_combo_assets.py) generó 42 animaciones de combate cuerpo a cuerpo con sus pistas de manos. Cubren 14 combinaciones de personaje y estilo, con tres golpes cada una. En [14 archivos](build/qa268/combos.log) difieren las duraciones del guion MSA y la animación GR2. El [catálogo generado](build/mounted-combos/manifest.json) conserva ambas. Las [dos pruebas adicionales](build/qa268/test-combos.log) comprobaron las fuentes, la sincronización y las ventanas de entrada e impacto.

Estas animaciones de ataque permanecen fuera del APK. Falta conectarlas al control táctil y al servidor, comprobar los impactos y reproducirlos en el otro cliente. El área mantiene 3 de 4 puntos.
