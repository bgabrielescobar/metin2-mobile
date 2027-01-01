# Hito 267 · Jinete y mascotas en el mapa

[APK 1.0.226](build/qa267/1.0.226.apk) · Código 328 · [Firma](build/qa267/apk-verify.log) · [Paquete](build/qa267/package.txt) · [Avance estimado](AVANCE-PORT.md) **73 %**.

SHA-256 `5389580ee2aeaec64465be44f1b045f8a9a15a8c1d6ddbbcd746b0a9672fb8ad`

## Qué se ve en Android

El jinete local adopta la postura de montar sobre el caballo. Al desmontar en **Aventura → Monturas**, el personaje vuelve al suelo y el caballo permanece junto a él mientras siga presente en el servidor. En **Aventura → Mascotas** se puede invocar a un compañero desbloqueado. El servidor establece 15 segundos de espera para cambiar de mascota.

[Caballo 20101 con jinete](build/qa267/party-companion-ride.png) · [Colmillo](build/qa267/party-companion-36001.png) · [Brisa](build/qa267/party-companion-36002.png) · [Bastión](build/qa267/party-companion-36003.png) · [Aurora](build/qa267/party-companion-36004.png) · [Umbría](build/qa267/party-companion-36005.png)

## Recursos y verificación

- [Conversión](herramientas/companion_assets.py) de nueve variantes de caballo y el lobo azul. Las otras cuatro mascotas usan los modelos ya incluidos. El catálogo combinado contiene 72 modelos y 230 animaciones. El cliente carga actores según su presencia en el mapa y da prioridad a la montura local.
- El APK incluye 27 pistas de la silla y 24 animaciones del jinete con sus 24 pistas de esqueleto para las armaduras. La silla se muestrea desde el hueso original de cada caballo. Las mallas de caballo se muestrean a 12 Hz y se interpolan. El presupuesto gráfico de actores se mantiene en 64 MiB.
- [468 pruebas aprobadas](build/qa267/regression.log), incluidas [tres de recursos](herramientas/tests_companions.py). Se comprobaron los tiempos de las animaciones para los ocho personajes y la presencia de los 14 modelos de compañeros en cada catálogo de mapa.
- [Sesión con servidor local](build/qa267/live1.json) en el emulador x86_64, mapa metin2_map_a1. Se registraron 159 dibujos del jinete antes de desmontar. Las cinco invocaciones se comprobaron por identificador de mascota dibujada y captura de pantalla.

- [Segunda sesión con control táctil](build/qa267/live2.json). En dos gestos de cuatro segundos el cliente registró 1.501,63 unidades de [carrera](build/qa267/party-companion-run.png) y 738,07 de [marcha](build/qa267/party-companion-walk.png). Se comprobó el regreso al reposo al soltar el control en ambos casos. Son distancias locales. Ambas sesiones confirmaron la eliminación de la cuenta temporal, el personaje y el acceso de pruebas.

## Pendientes

La sesión cubrió un guerrero con el caballo 20101. Las demás combinaciones de clase, armadura y caballo tienen validación de recursos. Quedan las pruebas visuales de esas variantes, los jinetes remotos, el combate montado y el equipo en la mano del jinete. La representación montada oculta el objeto de mano hasta disponer de las trayectorias correspondientes. Falta comparar el alcance con PC y probar en un teléfono ARM64. El área conserva 3 de 4 puntos.
