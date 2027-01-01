# Hito 320 · Proyectiles en combate multijugador

[Avance estimado](AVANCE-PORT.md) **92 %** (+0). [Siguiente versión con optimización del dibujo](HITO-321.md).

## Jade 1.0.274 · código 376

- [APK de prueba para 192.168.0.3](build/qa320/Metin2-Base-Android.apk) · [SHA-256](build/qa320/Metin2-Base-Android.apk.sha256).
- [APK para 192.168.0.8](entregas/Jade-1.0.274/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.274/Metin2-Base-Android.apk.sha256). Conserva la configuración habitual del proyecto. No se probó esa dirección.

[Compilación ARM64](build/qa320/arm64-v8a.log) · [Compilación x86_64](build/qa320/x86_64.log) · [Verificación de los paquetes](build/qa320/package.log).

## Cambios en el cliente

- [Nueve habilidades](plataformas/android/DarkStrikeEffects.inc) comparten un límite de 24 proyectiles remotos. Cada disparo libera su espacio al terminar la última capa de impacto y cerrar el intervalo de recepción de un segundo. El tope de seguridad sigue siendo de 6,2 s desde el lanzamiento.
- [El cálculo de duración](plataformas/android/FlightLifetime.h) usa los intervalos entre fotogramas a la frecuencia de cada capa y redondea hacia arriba al milisegundo. Se conserva la clave de personaje, generación y lanzamiento para evitar repeticiones. [El seguimiento genérico](plataformas/android/OffensiveUi.inc) omite los proyectiles con simulación propia.
- Golpe oscuro del sura deja una estela violeta y Talismán volador de la chamana deja una estela dorada. Los cambios visuales se aplican a los disparos remotos. El servidor sigue resolviendo los impactos y el daño.

## Pruebas

[Prueba de duración](herramientas/android_qa/flight_lifetime_test.cpp) en Android x86_64. Se simularon tres tandas de 24 entradas, con dos duraciones de impacto, identificadores reutilizados, recepción repetida y desbordamiento de reloj. [72 altas y 72 bajas, sin entradas residuales](build/qa320/flight_test.log). La simulación comprueba los tiempos y el recuento. No equivale a tener 24 personajes conectados.

[Ensayo multijugador](herramientas/volley_live_smoke.py) en el mapa 1. Dos suras y dos chamanas de nivel 5 aprenden sus habilidades por protocolo, eligen monstruos y compensan las diferencias de tiempo de lanzamiento. Android entra con un quinto personaje. El recuento de impactos visuales en Android se comprueba por separado del daño confirmado en los cuatro clientes de Windows.

| Sesión | Resultado |
| --- | --- |
| [Observación inicial](build/qa320a/result.json) | Cuatro efectos e impactos visuales. Faltó una confirmación de daño. Para evitar que dos atacantes elijan la misma víctima, el ensayo posterior divide los enemigos por identificador. |
| [Ataque táctil con captura](build/qa320b/result.json) | Cuatro lanzamientos remotos simultáneos, cuatro impactos, cuatro retiradas sin agotar el tiempo y daño de los cinco atacantes. [Captura del lanzamiento](build/qa320b/party-volley.png). |
| [Ataque táctil sin captura](build/qa320c/result.json) | Mismos recuentos y daño. Las [muestras](build/qa320c/samples.json) solo registraron un fotograma con estela. El siguiente hito aborda esta pausa al dibujar. |

El ensayo multijugador cubrió las habilidades 76 y 91. Quedan por validar las otras siete en esta escena y repetirla en un Samsung. Las pruebas nativas de [movimiento](build/qa320/m2_actor_motion_test.log), [selección](build/qa320/m2_actor_picking_test.log), [habilidades](build/qa320/m2_skills_client_test.log), [combos](build/qa320/m2_combo_client_test.log) y [ataques](build/qa320/m2_offensive_client_test.log) pasaron en el emulador. En el [ensayo de duelos](compartido/tests/offensive_client_test.cpp) se espera a que termine el intervalo entre ataques antes de comprobar el golpe de guerra. El juego conserva sus tiempos.

