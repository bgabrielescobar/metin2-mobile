# Hito 32 — Sombras del terreno, Android 0.32.0

Se incorporan los mapas de sombras originales del terreno de Shinsoo, Chunjo y Jinno, junto con la luz de fondo y el material de cada entorno. Las sombras fijas de edificios, árboles y decorado vuelven a aparecer sobre el suelo. El componente de lectura, cálculo de luz y combinación de colores es C++ compartido; PC conserva su renderer nativo.

## Recursos y cálculo

Cada ciudad aporta veinte shadowmap.dds de 256 × 256 píxeles. Se conservan sus bytes originales en el catálogo, junto con tres archivos de luz portables y un manifiesto: 64 archivos. La procedencia se comprueba contra 66 entradas PCK: sesenta texturas, tres entornos MSENV y tres setting.txt. No se generan imágenes nuevas ni se modifica contenido del servidor.

Las coordenadas siguen la matriz nativa: X local de celda / 25600 y −Y de render / 25600, con muestreo bilineal y bordes sujetos al límite de la textura. Se usa el nivel superior del DDS; el filtrado de estos mapas no utiliza mipmaps. Los parámetros de iluminación proceden de DirectionalLight/Background y Material. Se conservan dirección, activación, luz ambiente/difusa y material ambiente/difuso/emisivo. El estado original usa ambiente global cero, material en lugar de colores de vértices y especular desactivado.

La iluminación se calcula por vértice con las normales del terreno. Se sustituye la luz provisional del suelo por la luz del entorno. La composición conserva el orden de PC: primero las texturas del terreno con su niebla; después la multiplicación por sombra y luz, con niebla blanca en este segundo paso. La expresión equivalente es baseConNiebla × mezcla(blanco, sombra × luz, visibilidad). Así las sombras no oscurecen indebidamente el color de la niebla distante. La comprobación D3DX contrasta las matrices y 289 normales con la referencia de iluminación.

Los mapas de sombras usan los mismos vértices e índices del terreno y no añaden otro dibujado. Se cargan, reutilizan y retiran con la ventana de celdas. Cada textura añade 262144 bytes; nueve celdas añaden como máximo 2359296 bytes, incluidos en el presupuesto existente de 64 MiB para terreno. El reemplazo prepara las texturas antes de retirar las celdas anteriores y restaura los enlaces de las cuatro unidades de textura para proteger el resto del renderer y la interfaz.

## Validación

- 61 contratos CTest y 234 pruebas Python: datos de luz, valores inválidos, transformaciones D3DX, multiplicación, niebla blanca, sesenta texturas originales, procedencia, empaquetado y exportación.
- PC completo y Android ARM64/x86_64 compilados; 116 ELF comprobados para páginas de 16 KiB.
- Diecisiete contratos nativos en el Samsung, incluyendo los sesenta mapas de sombras y los tres entornos, además del agua y los contratos anteriores.
- Prueba LAN con tres personajes nuevos propios: tiendas e inventario, habilidades, combate y muerte de enemigos, cámara con obstáculos, cielo, bosque y río. Se comprueba que cada celda cargada tenga su textura de sombra, que todos los dibujados de terreno la usen y que la memoria permanezca dentro del límite.
- Arranque, teclado, Atrás, pausa/reanudación y tres recreaciones de actividad en el mismo proceso. Las tres cuentas temporales se retiran con personajes, índices, cachés y puerta QA.

La revisión visual cubre Shinsoo; los datos de las tres ciudades pasan los contratos de PC y del teléfono. La prueba y los hashes quedan en verificacion/hito-32.json. La entrega fija está en entregas/hito-32/ y las fuentes incluyen el catálogo dependencias/sombras-terreno, además de edificios, colisiones, árboles y agua.

## Comandos

Desde esta carpeta:

~~~powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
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
python -B herramientas/terrain_shadow_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/terrain_shadow_native_smoke.py
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
python -B herramientas/verificar_hito32.py --capturas-revisadas
python -B herramientas/entregar_hito32.py
~~~

Para regenerar solo el catálogo: python -B herramientas/terrain_shadow_assets.py. Después hay que recompilar el APK y repetir la verificación. Se conservan los requisitos de recursos, compiladores y dependencias de las entregas anteriores, así como sus controles explícitos para los cambios PC concurrentes.

## Alcance pendiente

Estas sombras están precalculadas en los recursos del mapa. Las sombras dinámicas de personajes y enemigos, el color de los actores bajo sombra, la iluminación completa de edificios, las luces de efectos y la variación temporal siguen pendientes. También faltan LOD de árboles distantes, balanceo de hojas, oclusión y fundido, colisiones entre actores, más clases y mapas. El port completo continúa en desarrollo; no se despliega un cliente PC o servidor nuevo en esta fase.
