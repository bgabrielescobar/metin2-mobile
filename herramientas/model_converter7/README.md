# Conversor local de modelos originales

Este programa usa la misma biblioteca **Granny estática de Windows** y las mismas APIs que el cliente PC para leer los modelos GR2, ligar el cabello al esqueleto del cuerpo y muestrear la animación original. No decompila la biblioteca ni requiere Granny en Android. Los GR2, MSA, MSM y DDS originales se abren para lectura y se conservan intactos.

## Compilar y convertir

Desde `metin2-local`, con Visual Studio Build Tools y CMake ya instalados:

```powershell
cmake -S proyecto-multiplataforma/herramientas/model_converter7 -B proyecto-multiplataforma/build/model-export7 -G "Visual Studio 17 2022" -A x64
cmake --build proyecto-multiplataforma/build/model-export7 --config Release -- /m:1
python -B proyecto-multiplataforma/herramientas/model_converter7/export_models.py
```

Si CMake no está en PATH, usa la ruta de su ejecutable de Build Tools. El proyecto aislado usa `client-src/extern/include/granny.h` y `client-src/extern/library/Granny/granny2_static.lib`; no cambia la compilación del cliente PC ni lo ejecuta.

El último comando convierte las ocho razas base con tres clips cada una y escribe `proyecto-multiplataforma/build/model-assets-hito08/`. Conserva la exportación anterior en `build/model-assets/`. `--race 0` limita la conversión al guerrero masculino; ese resultado parcial sirve para inspección y el empaquetador exige las ocho razas. `--output RUTA` permite elegir otro directorio de archivos generados y `--exporter RUTA` otro ejecutable ya compilado. Para volver a convertir se necesita el contenido original desempaquetado, además de los fuentes. Para compilar el APK con la dependencia de modelos ya exportada no hace falta ejecutar el SDK Windows.

Cada raza utiliza Shape0 y Hair0 del MSM correspondiente y los cambios de piel definidos por el script original. `idle` procede de `general/wait.msa`, `walk` de `general/walk.msa` y `run` de `general/run.msa`; se sigue el `MotionFileName` original de cada MSA hasta su GR2 real. Si falta un MSA o GR2, la conversión falla: no se sustituye por espera ni se genera movimiento artificial. El SDK produce posiciones y normales animadas a 15 muestras por segundo; el último fotograma corresponde al final de la duración real del GR2. Se utiliza la duración del SDK aunque difiera del MSA, como ocurre con varios archivos de `pc2`. El tiempo de reproducción utiliza esa duración exacta y el renderizador interpola entre muestras.

Se exportan cuerpo y cabello en una misma topología. El cabello utiliza `GrannyNewMeshBinding(hairSkeleton, bodySkeleton)` y las matrices animadas del cuerpo, como hace `CGrannyModelInstance` en PC. Las texturas se referencian mediante rutas relativas `ymir work/pc/...` o `ymir work/pc2/...`, con los cambios de piel aplicados. Android obtiene sus bytes originales de `PC.pck` y `pc2.pck`.

Los tres clips de cada raza conservan exactamente UV, índices y rangos de materiales; el wrapper comprueba el SHA256 de esa topología antes de aceptarlos. El renderizador puede compartirla y seleccionar las poses de espera, caminata o carrera por nombre.

La pose se obtiene con `GrannySampleModelAnimationsAccelerated` sin aplicar `GrannyUpdateModelMatrix`. Es la misma separación entre `UpdateWorldPose` y `UpdateTransform` del cliente PC (`client-src/src/EterGrnLib/ModelInstanceUpdate.cpp`). La traslación por el mapa debe aplicarse una sola vez desde el movimiento del personaje. No se resta una curva inventada a los vértices. Cada metadato registra la acumulación del MSA, el desplazamiento del centroide y la mediana en mitad/final del ciclo y sus máximos en todas las muestras para auditar esta separación.

## Formato M2MODEL v1

Todos los enteros y floats son de 32 bits, little endian. Las posiciones conservan las unidades/ejes del modelo original: no se añade una escala arbitraria ni se inventa movimiento.

| Offset | Campo |
|---|---|
| 0 | Ocho bytes `M2MODEL\0` |
| 8 | Versión: 1 |
| 12 | Cantidad de vértices |
| 16 | Cantidad de índices |
| 20 | Cantidad de rangos de material |
| 24 | Cantidad de fotogramas |
| 28 | FPS nominal, float |
| 32 | Duración real, float |
| 36 | Tres enteros reservados en cero |

Después de la cabecera de 48 bytes: UV float2 por vértice; índices uint32; rangos de material (`firstIndex`, `indexCount`, longitud uint32 y nombre de textura UTF-8 sin NUL); y fotogramas con posición float3 + normal float3 por vértice. Los rangos cubren los índices en orden. Los límites del conversor y del lector rechazan datos fuera de tamaño y componentes no finitos.

El manifiesto raíz conserva `format: "m2model-v1"` y `models: [{race, file, bytes, sha256, ...}]`. Esos campos legacy siguen apuntando a `idle`. Cada raza añade `animations: {idle: {...}, walk: {...}, run: {...}}`, con `file`, `bytes`, `sha256`, `metadata`, `metadata_sha256`, métricas, topología y texturas de cada clip. La cabecera binaria M2MODEL sigue en versión 1.

Cada `.m2model.json` registra el nombre del clip, MSA/GR2 de origen, métricas, huesos, texturas, cambios de piel, auditoría de movimiento y SHA256 de los inputs. También se identifican los hashes de la biblioteca SDK, cabecera, código del conversor, wrapper y ejecutable. La carpeta contiene 49 archivos: manifiesto y, para cada una de ocho razas, `raceN/{idle,walk,run}.m2model` y sus tres `.m2model.json`.

`model_assets.py` valida rutas, tamaños y hashes de los 49 archivos, exige los tres clips para todas las razas y mantiene lectura del manifiesto anterior de 17 archivos. El localizador prefiere la carpeta Hito08 si existe; `--model-root RUTA` permite una selección explícita durante la compilación. Para entregar la dependencia por separado:

```powershell
python -B proyecto-multiplataforma/herramientas/export_model_bundle.py --model-root proyecto-multiplataforma/build/model-assets-hito08
```

Se escribe en `proyecto-multiplataforma/entregas/hito-08/metin2-modelos-android-<hash-del-manifiesto>.zip`, con los 49 archivos y un manifiesto independiente de SHA256. El empaquetador verifica los hashes, los bytes leídos y el ZIP completo; no necesita ejecutar Granny.

## Alcance

Se prepara la **apariencia base**, con cabello inicial y animaciones reales de espera, caminata y carrera. Todavía no se exportan todas las armaduras, armas, accesorios o animaciones de combate. El formato contiene fotogramas deformados; no reemplaza aún un sistema de animación esquelética con mezclas, adjuntos y eventos.

La raza 7 contiene un vértice original sin normal que no está referenciado por ningún triángulo. Se conservan esos bytes; el lector permite normales nulas únicamente en vértices que no se dibujan.
