# Hito 26 — Skybox original, Android 0.26.0

Las tres ciudades iniciales usan su entorno original A1/B1/C1: cubo de color con cuatro bandas superiores y una inferior, dos tapas, y plano de nubes con la textura original `clouds_zone01.tga`. Se conservan los dos colores de cada banda, la escala y altura del plano, las UV, la velocidad y la operación de mezcla del cliente PC. El cielo suma 138 vértices y menos de 2 MiB de memoria gráfica. No se generaron imágenes nuevas.

El cielo está centrado en la cámara: girar cambia la vista, caminar no desplaza el cielo y el zoom conserva su distancia aparente. Comparte la cámara real del terreno, incluida la corrección de altura por colisión. Se dibuja detrás del terreno y los actores, sin escribir profundidad y restaurando el estado de OpenGL. La proyección se adapta al formato del teléfono; no mantiene la relación 4:3 fija del plano de nubes antiguo.

Para mirar el horizonte, arrastra hacia arriba sobre una zona libre del mundo. La inclinación mínima pasa de 25 a 5 grados; el encuadre inicial sigue igual. El giro y el gesto de pinza existentes siguen disponibles. En la vista inicial hacia el suelo puede no verse el cielo.

La lectura del recurso, la validación y la geometría están en el núcleo C++ compartido. Android utiliza `SkyView`; Windows conserva el renderer original `EterLib/SkyBox.cpp`. Se compila la base compartida en ambas plataformas, sin reemplazar el cliente PC instalado.

Validación de esta entrega: 45 contratos compartidos, 165 comprobaciones Python, diez contratos nativos en el Samsung con los tres recursos originales, compilación PC y dos ABI Android, auditoría de 116 ELF y comparación de siete fuentes con sus PCK. La prueba LAN observa horizonte, giro, zoom, avance de las nubes, una segunda entrada y regresión de habilidades/combate; sus dos cuentas QA se eliminan al finalizar. Las capturas y comprobaciones concretas están en `verificacion/hito-26.json`.

Reconstrucción desde esta carpeta:

```powershell
python -B herramientas/skybox_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_cielo.py
python -B herramientas/verificar_recursos_mobs.py
python -B herramientas/verificar_recursos_efectos.py
python -B herramientas/verificar_recursos_giro.py
python -B herramientas/verificar_recursos_habilidades.py
python -B herramientas/verificar_recursos_combo.py
python -B herramientas/verify_python_artifacts.py
python -B herramientas/android_smoke.py --install --exercise
python -B herramientas/skybox_live_smoke.py
python -B herramientas/skybox_native_smoke.py
python -B herramientas/verificar_hito26.py --capturas-revisadas
python -B herramientas/entregar_hito26.py
```

Antes de la prueba LAN, la aplicación debe estar visible y el servidor local iniciado. El helper de prueba Android puede dejar la app en segundo plano; ábrela de nuevo antes de la prueba LAN. Si una prueba queda interrumpida, recupera solo sus cuentas QA con `python -B herramientas/skybox_live_smoke.py --recover build/resultado-world-live-android.json`.

Las fuentes incluyen `dependencias/cielos-android`; reconstruir no exige volver a exportar los cielos. Para exportarlos, sí hacen falta los recursos originales y el lector de paquetes ya compilado. Se reutilizan las seis dependencias históricas indicadas en el recibo de entrega; SDK y compiladores se instalan aparte.

Pendientes de este apartado: otros mapas, destello solar, niebla y transiciones de entorno/día y noche. El alcance del port del mundo sigue siendo el de los hitos anteriores; el skybox no amplía la distancia de carga del terreno.
