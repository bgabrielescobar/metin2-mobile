# Hito 02 — recursos originales en Android

Verificado el 29 de octubre de 2026. El resultado estructurado está en `verificacion/hito-02.json`; la evidencia del primer hito se conserva en `verificacion/hito-01.json`.

## Implementado

- `M2::PackReader` es el mismo lector usado por el cliente de PC a través de `CPack` y por Android. Lee el formato existente de 40/310 bytes, descifra XChaCha20 y descomprime Zstd. PC conserva mmap y su pool de buffers; Android prepara los paquetes del APK en su almacenamiento privado y lee cada recurso bajo demanda.
- Valida nombres terminados, tamaños, límites de índice y recurso, offsets, una sola trama Zstd y ventana máxima de descompresión. El límite predeterminado por recurso es 256 MiB. Las lecturas concurrentes necesitan salidas distintas; abrir/cerrar un lector no debe coincidir con lecturas.
- `M2::TextureDecoder` convierte DDS DXT1/3/5 o RGB, JPEG, PNG y TGA a RGBA8 sin Direct3D. El límite predeterminado de imagen es 64 MiB. Rechaza DDS DX10, cubemaps y volúmenes; no sustituye todavía el cargador gráfico del juego de PC.
- Parser `.sub` original con comprobación de rectángulos contra el atlas. El fondo `login.jpg` mide 1024×1024, y su descriptor recorta 1024×768.
- Android dibuja fondo, marcos, botones, ranuras, equipo e iconos originales de `ETC.pck` e `icon.pck`. Lee también `game.py` de `root.pck` para verificar identidad; no ejecuta ese script.
- La pantalla usa un lienzo lógico 1024×768 ajustado al área disponible, conservando proporciones y el arte del cliente. «Ver interfaz» y «Volver» funcionan con toque; Atrás regresa o cierra la vista inicial. Se cancela la pulsación al perder foco o introducir otro dedo.
- El texto de esta base se rasteriza con FreeType y una fuente Android del sistema. La integración del sistema de texto y UI Python del juego queda para la siguiente fase.

## Comprobaciones

| Componente | Evidencia |
|---|---|
| Núcleo Windows | Ocho pruebas CTest aprobadas: red, paquetes, corrupción, concurrencia, imágenes, `.sub` y regresión gráfica |
| Paquetes completos | 91 `.pck`, 54.227 recursos y 2.140.174.953 bytes descomprimidos correctamente |
| Cliente y PackMaker Windows | Compilación MSVC x64 Release; adaptador `CPack` real probado con buffers y lecturas concurrentes |
| Android ARM64 y x86_64 | Compilados con NDK r27d; x86_64 no ejecutado en hardware |
| APK | Firma v2/v3 verificada; ambos ABI y tres paquetes originales incluidos |
| Teléfono | SM-S731B, API 36, Xclipse 940 a través de ANGLE/Vulkan |
| Recursos PC/Android | Los bytes de los 25 recursos cargados y las imágenes RGBA coinciden por SHA256 |
| Interacción y ciclo de vida | Botones de ida/vuelta, Atrás de Android y Home/reanudación comprobados; texturas recreadas al recuperar EGL |
| Pantalla | Captura física de 2340×1080; controles y marcos originales visibles |

Los detalles locales están en `build/logs/`, `build/telefono/` y los archivos `build/resultado-*.json`. `android_smoke.py` verifica que el teléfono esté desbloqueado y nuestra aplicación esté al frente antes de capturar o tocar. Compara contra los paquetes extraídos del mismo APK para evitar diferencias debidas a cambios posteriores del contenido del PC.

## Alcance y siguiente paso

**La pantalla del inventario es una vista previa de recursos, con objetos de muestra. Todavía no es Metin2 jugable en Android.** Faltan el intérprete Python y sus módulos, sockets y acceso al servidor, mapas, modelos, animaciones, combate y conexión de los sistemas personalizados a la interfaz móvil.

La siguiente fase debe integrar la plataforma y Python para ejecutar la pantalla de acceso original, y después el transporte de red. Granny y SpeedTree siguen siendo dependencias Windows que requieren resolver su carga o reemplazo en Android.

Los comandos de esta fase generan un ejecutable de PC separado y actualizan la app Android de desarrollo; no copian el ejecutable al cliente instalado ni reinician el servidor. Se observaron cambios concurrentes de `root.pck`, scripts de venta y ejecutables instalados del cliente/servidor respecto a la captura del hito 01; quedan registrados en la auditoría. Se conservaron esos archivos.

Capturas del APK verificado: `verificacion/hito-02-inicio.png` y `verificacion/hito-02-inventario.png`. Los segmentos ELF de ambas arquitecturas tienen alineación de 16 KiB.

Las entregas del hito 01 se conservan como historial. `entregas/hito-02/` guarda los fuentes actualizados y los tres paquetes exactos usados por la nueva base Android; no incluye una copia de las cuentas ni de las bases de datos.
