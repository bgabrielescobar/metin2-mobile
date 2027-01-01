# Hito 306 · Diez cruces en el Samsung SM-S731B

**Avance estimado del 85 % al 86 %.** Atlas, portales y cambios de mapa pasa de 3 a 4 por la validación física del alcance principal. Se compararon las rutas con los datos del atlas y del servidor de PC y las posiciones verificadas por el cliente nativo. Las ocho rutas del [perfil adicional](HITO-305.md) coinciden también con el emulador en destino y altura. Los personajes empezaron junto al portal. La muestra cubre diez de las 65 posiciones del atlas ampliado, incluido el cambio entre procesos de 10016.

Las tres regiones adicionales siguen disponibles solo en el canal de pruebas. Para 10061 se usa la entrada transitable de Town.txt del perfil aislado. El servidor habitual conserva sus datos originales.

| Ruta | Mapas | Primer intento | Prueba completada |
| --- | --- | --- | --- |
| extra-flame | 62 → 74 | [ANDROID_OPERATION_FAILED](build/qa306/samsung/extra-flame.json) | [Informe](build/qa306/retry/extra-flame.json) · [Captura](build/qa306/retry/extra-flame.png) |
| extra-trent | 67 → 75 | [OK](build/qa306/samsung/extra-trent.json) | [Informe](build/qa306/samsung/extra-trent.json) · [Captura](build/qa306/samsung/extra-trent.png) |
| extra-trent2 | 68 → 76 | [OK](build/qa306/samsung/extra-trent2.json) | [Informe](build/qa306/samsung/extra-trent2.json) · [Captura](build/qa306/samsung/extra-trent2.png) |
| extra-flameSouth | 74 → 62 | [ANDROID_CONTROL_INVALID](build/qa306/samsung/extra-flameSouth.json) | [Informe](build/qa306/retry/extra-flameSouth.json) · [Captura](build/qa306/retry/extra-flameSouth.png) |
| extra-flameNorth | 74 → 62 | [OK](build/qa306/samsung/extra-flameNorth.json) | [Informe](build/qa306/samsung/extra-flameNorth.json) · [Captura](build/qa306/samsung/extra-flameNorth.png) |
| extra-flameEast | 74 → 62 | [OK](build/qa306/samsung/extra-flameEast.json) | [Informe](build/qa306/samsung/extra-flameEast.json) · [Captura](build/qa306/samsung/extra-flameEast.png) |
| extra-trentReturn | 75 → 67 | [OK](build/qa306/samsung/extra-trentReturn.json) | [Informe](build/qa306/samsung/extra-trentReturn.json) · [Captura](build/qa306/samsung/extra-trentReturn.png) |
| extra-trent2Return | 76 → 68 | [OK](build/qa306/samsung/extra-trent2Return.json) | [Informe](build/qa306/samsung/extra-trent2Return.json) · [Captura](build/qa306/samsung/extra-trent2Return.png) |
| warp-10016 | 63 → 104 | [OK](build/qa306/samsung/warp-10016.json) | [Informe](build/qa306/samsung/warp-10016.json) · [Captura](build/qa306/samsung/warp-10016.png) |
| warp-10028 | 67 → 68 | [OK](build/qa306/samsung/warp-10028.json) | [Informe](build/qa306/samsung/warp-10028.json) · [Captura](build/qa306/samsung/warp-10028.png) |

El primer intento de entrada a Fuego falló antes de autenticar. La salida sur alcanzó el destino y falló al cerrar la sesión. Se incorporó la espera de controles y el reintento de lecturas ADB al [programa de pruebas](herramientas/portal_live_smoke.py). Las dos rutas pasaron al repetirlas. Las [tres pruebas unitarias](herramientas/tests_portal_phone.py) cubren controles tardíos, ausentes y fallos de envío sin repetir toques.

## Comparación en el mapa inicial

Una sesión por versión con un guerrero de nivel 1 en metin2_map_a1. Diez muestras por sesión durante 90 segundos. Se excluyen los primeros diez segundos de la mediana. El máximo incluye la carga inicial y solo representa los instantes muestreados.

| APK | Mediana PSS | Máximo PSS observado | Dibujos del personaje por segundo |
| --- | ---: | ---: | ---: |
| [1.0.253](build/qa306/samples-253.jsonl) | 403,6 MiB | 455,2 MiB | 59,91 |
| [1.0.264](build/qa306/samples-264.jsonl) | 410,2 MiB | 450,5 MiB | 60,01 |

La mediana subió 6,7 MiB según los valores sin redondear. El contador de dibujo del personaje se mantuvo cerca de 60 por segundo. Para evaluar los FPS presentados, el combate y la estabilidad prolongada hacen falta mediciones específicas. Rendimiento conserva 3 puntos.

[Resumen](build/qa306/summary.json) generado con `python herramientas/check_samsung_portals.py`. El [cierre](build/qa306/cleanup.log) verificó cero cuentas, personajes e índices temporales y detuvo los seis procesos de prueba. Se restauró el ajuste de pantalla por USB.
