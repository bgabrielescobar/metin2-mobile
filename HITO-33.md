# Hito 33 — Sombras dinámicas, Android 0.33.0

La 0.33.0 está instalada y probada en el Samsung. Las tres cuentas QA y sus datos temporales quedaron retirados.

Se añade la sombra animada del personaje, su arma equipada y los NPC/enemigos compatibles. El cálculo de proyección es C++ compartido para PC y Android; PC conserva su renderer nativo. La silueta procede de la geometría y las poses originales ya cargadas, sin imágenes nuevas ni otra copia de las animaciones.

## Proyección y render

La configuración normal de PC utiliza una textura RGB565 de 512 × 512 píxeles, profundidad D16 y un borde blanco de un píxel. La cámara de luz está desplazada −2165, −1250, +4330 unidades respecto al objetivo de la cámara del juego. La proyección ortogonal cubre 2550 unidades, con planos 1 y 15000. La silueta usa el color nativo 0xFF808080 y el muestreo bilineal del mapa de sombras.

Se conserva el límite estricto de distancia horizontal menor de 2500 unidades. El renderer móvil admite hasta 96 actores cercanos, además del protagonista y sus armas; se priorizan por distancia. Los cadáveres de enemigos dejan de generar sombra, mientras su animación de muerte sigue visible hasta que el servidor retira el actor. No se alteran la IA, los puntos de vida ni las reglas del servidor.

El paso de sombra reutiliza los buffers de vértices animados y los índices de CharacterView/ActorView. Interpola los mismos dos fotogramas que el cuerpo visible. El arma reutiliza el seguimiento de huesos y la pose del cuerpo. Los enemigos y sus sombras comparten la misma muestra de tiempo y clip. El paso no incrementa los contadores de dibujado o animación del cuerpo visible.

GLES usa el origen vertical de textura de forma distinta a Direct3D. El raster de la cámara de luz invierte Y para conservar los valores numéricos de UV del cliente PC. La referencia D3DX compara 1125 componentes de vista, proyección y textura; el error máximo observado en Windows fue 0.000015378.

El terreno combina la sombra dinámica con su sombra precalculada y la luz original, antes de la niebla blanca del segundo paso. El borde blanco y el modo clamp mantienen sin oscurecer los puntos fuera del mapa de luz. No se añade otro pase de terreno.

La textura de color y el buffer de profundidad suman 1048576 bytes de memoria GPU. No aumentan los bytes de poses o texturas de los personajes. El estado de framebuffer, profundidad, viewport, texturas, programa, dithering y lectura de píxeles se restaura al terminar el paso. La entrada al mundo y la recuperación del contexto crean de nuevo los recursos necesarios; al salir se destruyen.

## Verificación

64 contratos CTest y 246 pruebas Python. Incluyen proyección D3DX, dirección vertical GLES, límites de emisores, color y configuración nativa, lectura de silueta, detección de cambios y borde blanco, procedencia y exportación completa.

Pasaron dieciocho contratos nativos y las tres escenas QA propias de ciudad, combate y orilla. Se revisaron veintiuna capturas. La puerta QA permite leer la textura de sombra de la GPU una vez por segundo: se comprueban píxeles no blancos, borde intacto y cambios de la silueta animada, además de la sincronización de cuerpo y arma. Esta lectura no se ejecuta durante el uso normal del cliente.

Se conserva la regresión de tiendas, inventario, habilidades, daño recibido, muerte de enemigos, cielo, árboles, agua y gestos de cámara. También se comprueban pausa/reanudación y tres recreaciones de actividad en el mismo proceso. Las cuentas, personajes, índices, cachés, ejecutables temporales y puerta QA deben quedar retirados antes de generar la entrega.

PC completo y Android ARM64/x86_64 compilan. Los 116 ELF del APK se comprueban para páginas de 16 KiB. La prueba queda enlazada a los hashes en verificacion/hito-33.json; la entrega fija se genera en entregas/hito-33/.

La lectura de GPU observó 574 píxeles de silueta y 74 cambios de máscara en ciudad; 2924 píxeles y 60 cambios en combate; 207 píxeles y 23 cambios en la orilla. Las tres escenas conservaron el borde blanco y registraron cero errores del framebuffer. Los contadores de sombra del cuerpo coincidieron con los fotogramas renderizados: 8956, 7306 y 2879, respectivamente.

La prueba de arranque ahora exige que la ventana real de la app tenga el foco de entrada. La actividad marcada como reanudada no basta si Android conserva su pantalla de inicio. La instalación inicial mostró ese estado; reiniciar nuestra aplicación recuperó la ventana y la prueba completa pasó.

## Comandos

Desde esta carpeta:

~~~powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_sombras_dinamicas.py
python -B herramientas/verificar_recursos_sombras.py
python -B herramientas/verificar_recursos_agua.py
python -B herramientas/verificar_recursos_arboles.py
python -B herramientas/verificar_recursos_colisiones.py
python -B herramientas/verificar_recursos_objetos.py --preserve-unit-scale-transform
python -B herramientas/verificar_recursos_niebla.py
python -B herramientas/verificar_recursos_cielo.py
python -B herramientas/verificar_recursos_mobs.py --preserve-pending-npc-append
python -B herramientas/verificar_recursos_efectos.py
python -B herramientas/verificar_recursos_giro.py
python -B herramientas/verificar_recursos_habilidades.py
python -B herramientas/verificar_recursos_combo.py
python -B herramientas/verify_python_artifacts.py
python -B herramientas/android_smoke.py --install --exercise --serial R5CY93RPZVD
& "$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe" -s R5CY93RPZVD shell am start -n dev.metin2local.portable/.GameActivity
python -B herramientas/dynamic_shadow_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/dynamic_shadow_native_smoke.py
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
python -B herramientas/verificar_hito33.py --capturas-revisadas
python -B herramientas/entregar_hito33.py
~~~

Para regenerar la configuración: python -B herramientas/dynamic_shadow_assets.py. El generador comprueba los parámetros en las fuentes nativas y registra sus hashes. Después se debe recompilar el APK y repetir su verificación. La dependencia sombras-dinamicas contiene solo la configuración portable y su manifiesto; se mantienen las dependencias y recursos originales de las entregas anteriores.

## Alcance y pendientes

Esta fase proyecta las sombras sobre el terreno. Su recepción en edificios y objetos, el color de los actores al entrar en sombra, monturas, otras clases y familias de enemigos siguen pendientes. Se usa la calidad normal de 512; no se incorpora un menú de calidad nuevo. También faltan LOD de árboles distantes, balanceo de hojas, oclusión y fundido, colisiones entre actores y otros mapas. El port completo sigue en desarrollo.
