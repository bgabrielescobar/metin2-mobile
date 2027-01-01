# Hito 339 · Jade 1.0.296 · Cielos regionales y acceso a Monte Trueno

[APK para la LAN del PC](entregas/Jade-1.0.296-LAN-PC/Metin2-Base-Android.apk) · [Atlas de cielos y llegadas](build/qa339/galeria.html) · [Auditoría de portales](build/qa339/review.json) · [Avance](AVANCE-PORT.md)

## Qué cambió en Android

- La [conversión de entornos](herramientas/region_assets.py) comprueba la configuración propia del mapa antes del directorio global, siguiendo el [cargador de PC](../client-src/src/GameLib/MapOutdoorLoad.cpp). Se revisaron los [69 mapas](build/qa339/env-report.json). Cambiaron 47 recursos en 15 mapas, incluidos diez perfiles de niebla, nueve de iluminación, seis de cielo, dos de nubes y veinte texturas de cielo.
- El [lector de luz](compartido/src/TerrainShadow.cpp) admite el rojo ambiental de 1,040196 del Bosque Rojo antes de la modulación con el material. La variante trent02_a utiliza su archivo local, con rojo de 0,397059. El color final sigue limitado al intervalo de 0 a 1.
- T1 pide map_b_fielddungeon2.msenv, ausente en los archivos disponibles. Se eligió t1.msenv y se dejó constancia en el informe. La equivalencia visual de esa sustitución queda pendiente.
- [Cabo Dragón, Bahía Arena Negra, Bosque de la Niebla y Monte Trueno](plataformas/android/SkyView.cpp) usan cinco caras originales cada uno, con la orientación del [cliente de PC](../client-src/src/EterLib/SkyBox.cpp). Los DDS se conservan a 1024 × 1024 en la APK. Para el móvil se prepara un nivel de 512 × 512 y se sube una cara por etapa, con 5 MiB de texturas por cielo. Se omite la capa de nubes cuando el mapa no la define.

## Fallo de carga corregido

En la 1.0.295 se reproducía el mismo error de presupuesto de árboles al [entrar](build/qa339c/route-302-10104/stages.jsonl) y al [salir](build/qa339c/route-304-10105/stages.jsonl) del Monte Trueno. En la 1.0.296, el [ajuste de memoria](plataformas/android/TreeTextureBudget.h) conserva el límite de 32 MiB por mapa. Si la siguiente reserva lo superaría, reduce a la mitad cada dimensión de una textura grande ya preparada y pondera el color por transparencia para preservar los bordes del follaje.

La [prueba nativa del presupuesto](build/qa339/tree-check.log) empleó los tamaños de mallas y texturas de la APK. Solo Monte Trueno precisó una reducción. El total calculado pasó de 34.716.812 a 30.522.508 bytes. Los [contadores de la partida](build/qa339d/route-302-10104/scene.json) registraron 4.308.036 bytes de geometría y 26.214.472 de texturas, exactamente el total previsto. Se mantuvieron los 40 modelos y las 23 texturas. El ahorro de 4 MiB corresponde a los recursos de árboles de este mapa.

## Pruebas

Los cinco portales pasaron en el emulador Android 14 x86-64 a 1280 × 720 con la misma APK de prueba 1.0.296. Se usaron personajes temporales y un servidor local aislado. Se verificaron mapa, posición, altura, llegada, iluminación del personaje, niebla, cielo, sombras y limpieza. Las herramientas leen los informes en UTF-8 y admiten las mayúsculas del atlas original.

| Recorrido | Portal | Captura de llegada |
| --- | --- | --- |
| Monte Trueno a Bosque de la Niebla | 10105 | [Mapa 302](build/android-qa339d-route-304-10105.png) |
| Bosque de la Niebla a Monte Trueno | 10104 | [Mapa 304](build/android-qa339d-route-302-10104.png) |
| Cabo Dragón a Bahía Arena Negra | 10101 | [Mapa 303](build/android-qa339d-route-301-10101.png) |
| Bahía Arena Negra a Cabo Dragón | 10100 | [Mapa 301](build/android-qa339d-route-303-10100.png) |
| Bosque a Bosque Rojo | 10028 | [Mapa 68](build/android-qa339d-warp-10028.png) |

La [prueba gráfica](build/qa339/egl.log) utilizó el renderizador de Android en una superficie independiente con los recursos de la 1.0.295. Se comprobó que los recursos de cielo, niebla y sombras coinciden byte por byte en la 1.0.296 (1.223 archivos). El error máximo en las 20 caras sin nubes fue de un nivel sobre 255 frente a las texturas preparadas para móvil. No se realizó una comparación de capturas del cliente de PC con el teléfono.

Pasaron [25 comprobaciones negativas del informe](herramientas/check_environment_portals.py), [274 pruebas de herramientas](build/qa339/suite-final.log) y [cuatro pruebas nativas](build/qa339/tests.log). Las dos APK de la versión final tienen firma de depuración v2 y v3 y [13.008 entradas comunes](build/qa339/release/comparison.json), con código ARM64 y x86-64 coincidente.

## Red y avance

La APK LAN usa 192.168.0.6. El servidor habitual conserva 192.168.0.8. Antes de jugar en LAN deben coincidir. [Comprobar LAN](entregas/Jade-1.0.296-LAN-PC/Comprobar%20LAN.cmd) permite revisarlo desde este proyecto. La prueba usó un perfil privado en 127.0.0.1 y al cerrar se restauró la configuración previa. Se retiró el emulador temporal Jade339 y el contenedor aislado quedó detenido.

**Avance total estimado del port · 96 % (+0).** Se mantienen 3 de 4 puntos en renderizado hasta validar las escenas en el teléfono físico. Tampoco se han cerrado en el Samsung las comprobaciones de guerras de gremios, escucha de audio y estabilidad prolongada.
