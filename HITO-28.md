# Hito 28 — Edificios y objetos originales, Android 0.28.0

Las tres ciudades iniciales muestran las referencias Building de sus archivos AreaData/Property: casas, puertas, muros, rocas, carros y otros objetos estáticos. El catálogo contiene 208 modelos, 129 texturas y 2.054 colocaciones: 601 en Shinsoo, 888 en Chunjo y 565 en Jinno. Cada objeto conserva sus coordenadas nativas, altura adicional y rotación del cliente PC. Las 36 combinaciones del contrato de transformación se comparan con D3DX original.

Un exportador independiente usa el mismo SDK Granny del cliente de PC para obtener la pose de referencia de todos los modelos y sus mallas. Los 208 recursos originales no contienen animaciones. El formato portátil existente recibe dos muestras idénticas por compatibilidad; el renderer estático utiliza una sola. No se añadieron animaciones ni imágenes generadas. El conversor anterior de personajes, armas y enemigos conserva sus fuentes.

Android comparte mallas entre colocaciones, reutiliza texturas por mapa y agrupa los dibujos opacos mediante instancias. Los materiales transparentes conservan la clasificación del SDK y se dibujan detrás hacia delante después de los personajes. Se aplican la cámara real y la niebla del hito 27. Se dibujan las colocaciones de las nueve celdas activas y se descartan por el volumen completo del modelo. Al cambiar de sesión o perder el contexto se liberan sus recursos; al recuperar el contexto se vuelven a preparar.

Los gestos de cámara activos aplican también la posición final recibida al soltar el dedo. Así se conserva el desplazamiento o la escala final cuando hay movimientos agrupados en el evento de liberación. Los toques de interfaz, las cancelaciones y el dedo restante de una pinza mantienen sus guardas para evitar órdenes de caminar. El contrato de cámara prueba estos casos tanto en PC como en el teléfono.

El presupuesto de estos objetos es de 48 MiB en GPU. La medición de geometría, instancias y texturas con mipmaps da 27.693.640 bytes en Shinsoo, 31.104.336 en Chunjo y 27.867.036 en Jinno. El APK incorpora unos 29,2 MB de recursos originales y derivados; no necesita incluir entero el paquete Zone.

Esta fase añade la representación visual. Se conserva la navegación y colisión del terreno existente. Quedan pendientes las colisiones detalladas de los objetos, las alturas transitables de estructuras, la colisión/ocultación de cámara y la selección de actores con oclusión por edificios. Al acercar la cámara puede atravesar una pared. Árboles, agua, efectos ambientales, sombras e iluminación original completa también siguen pendientes. Una propiedad antigua referencia un modelo ausente; sus tres colocaciones de Chunjo quedan registradas como no disponibles.

Validación de entrega: 50 contratos compartidos, 186 comprobaciones Python y trece contratos nativos en el Samsung. Se vuelven a exportar las 208 mallas y comparar sus bytes con el SDK, se comprueban 605 fuentes PCK y se decodifican todas las texturas. PC y las dos arquitecturas Android compilan; 116 ELF mantienen sus comprobaciones. La prueba física cubre Shinsoo, edificios con giro y zoom, segunda entrada, niebla, habilidades y combate. Chunjo y Jinno pasan la auditoría de recursos y memoria y los contratos nativos de colocaciones. Los resultados concretos y las nueve capturas revisadas están en `verificacion/hito-28.json`.

La primera ejecución visual exigía erróneamente que cada encuadre del campo de combate contuviera un objeto estático visible. Se corrigió esa condición: la ciudad debe mostrar objetos; en un campo abierto se comprueban el catálogo residente, los dibujos acumulados y el descarte completo de colocaciones. Se añadió una prueba de esa condición y se repitió la verificación LAN con cuentas temporales nuevas. Todas las cuentas QA se retiran al terminar.

Durante el trabajo apareció una fila local nueva en `client/assets/root/npclist.txt`, para `36100 skeleton_soldier_scythe`. Esa edición queda intacta y todavía no está en el paquete root ni en este APK. La auditoría de actores admite explícitamente ese añadido pendiente solo si conserva byte por byte el archivo original como prefijo, añade referencias ajenas a los cinco modelos del catálogo y los paquetes auditados coinciden con el APK. Cualquier cambio en el prefijo o en los paquetes sigue haciendo fallar la comprobación. El informe de recursos registra ambas huellas y el añadido no incluido.

Reconstrucción desde esta carpeta:

```powershell
# Solo para regenerar las mallas: requiere contenido original, SDK y compilador.
cmake -S herramientas/object_converter28 -B build/object-export28 -G "Visual Studio 17 2022" -A x64
cmake --build build/object-export28 --config Release
python -B herramientas/world_objects_assets.py

python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_objetos.py
python -B herramientas/verificar_recursos_niebla.py
python -B herramientas/verificar_recursos_cielo.py
python -B herramientas/verificar_recursos_mobs.py --preserve-pending-npc-append
python -B herramientas/verificar_recursos_efectos.py
python -B herramientas/verificar_recursos_giro.py
python -B herramientas/verificar_recursos_habilidades.py
python -B herramientas/verificar_recursos_combo.py
python -B herramientas/verify_python_artifacts.py
python -B herramientas/android_smoke.py --install --exercise
python -B herramientas/world_objects_live_smoke.py
python -B herramientas/world_objects_native_smoke.py
python -B herramientas/verificar_hito28.py --capturas-revisadas
python -B herramientas/entregar_hito28.py
```

Las fuentes incluyen `dependencias/objetos-mundo`; compilar el APK no exige volver a convertir las mallas. Para auditar su origen sí se necesita el conversor ya compilado y el contenido original. Se reutilizan las seis dependencias históricas indicadas en el recibo. El servidor local debe estar iniciado y la app visible para la prueba LAN; después del smoke de Android vuelve a abrir la app. La recuperación de cuentas interrumpidas se ejecuta con `python -B herramientas/world_objects_live_smoke.py --recover build/resultado-world-live-android.json`.

La lógica de recursos, colocaciones y transformaciones sigue en la base C++ compartida. Windows conserva su renderer original; no se reemplazó el cliente PC instalado ni el servidor. El port completo del juego sigue en desarrollo.
