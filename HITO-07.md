# Hito 07 — personajes originales y animación

Versión **0.7.0 verificada en el teléfono el 30 de octubre de 2026**. En SM-S731B, ARM64 y API 36 se comprobó el guerrero masculino con cuerpo, cabello, texturas y animación original de reposo, sobre una celda de Shinsoo. Se observaron 93 dibujos y 12 cambios de muestra; Volver y la limpieza del personaje temporal pasaron. Los ocho modelos están comprobados mediante el lector Windows; siete de ellos todavía no se han observado en el teléfono. x86_64 está compilado y auditado, sin ejecución física.

## Implementación

El personaje principal se selecciona por la raza que envía el servidor. Se cargan su cuerpo base, cabello inicial y animación original de reposo. La cámara utiliza las mismas coordenadas que el terreno y sigue la posición real de aparición, con escala original 1.0.

Los modelos `.gr2` se convierten **en Windows**, usando las APIs del SDK Granny que ya incluye el proyecto. El conversor obtiene mallas, índices, UV y materiales, comparte la pose del cuerpo con el cabello y muestrea la deformación real del reposo a 15 muestras por segundo. Android carga los datos portables e interpola entre muestras. No se inventa el movimiento ni se convierte el SDK de Windows en una dependencia Android.

Los originales permanecen intactos. Los manifiestos registran los hashes del SDK, código del conversor, ejecutable, scripts MSM/MSA, modelos GR2, texturas y cambios de piel. Las duraciones vienen del SDK, como en la reproducción PC; algunas difieren de la duración declarada en el MSA.

| Raza | Modelo base |
|---|---|
| 0 | Guerrero masculino |
| 1 | Ninja femenina |
| 2 | Sura masculino |
| 3 | Chamana |
| 4 | Guerrera |
| 5 | Ninja masculino |
| 6 | Sura femenina |
| 7 | Chamán masculino |

La apariencia es **base**: todavía no se representan armaduras, armas y peinados equipados. Tampoco hay movimiento, ataque, combate o representación de otros actores del servidor. El terreno continúa usando el minimapa original proyectado sobre sus alturas; materiales por capas, edificios y vegetación quedan pendientes.

## Archivos y formato

| Ruta relativa al proyecto | Función |
|---|---|
| `herramientas/model_converter7/` | Conversor Windows y exportación de las ocho razas |
| `compartido/include/m2/model/ModelData.h` / `compartido/src/ModelData.cpp` | Lector portable y muestreo de cuadros |
| `plataformas/android/CharacterView.cpp` | Texturas, interpolación y dibujo GLES3 |
| `plataformas/android/TerrainView.cpp` | Cámara común y posición del personaje |
| `herramientas/model_assets.py` | Localización, hashes y empaquetado de modelos |
| `herramientas/export_model_bundle.py` | ZIP portable de la dependencia generada |

M2MODEL v1 tiene una cabecera de 48 bytes, UV, índices de 32 bits, rangos de materiales y posiciones/normales por muestra. El lector valida tamaños, límites, índices, materiales, números finitos y rutas relativas. Admite una normal cero únicamente si el vértice no pertenece a ningún triángulo, caso real presente en la raza 7. No altera esos datos originales.

El renderer conserva/restaura el estado GL. Limita las texturas de un personaje a 64 MiB RGBA en conjunto y valida el máximo de textura del dispositivo. La geometría conserva su tamaño original; se acercó la cámara.

## Comprobaciones realizadas

- **14 contratos CTest aprobados**, incluidos el lector de modelos y los ocho archivos originales convertidos.
- Los modelos tienen 21–41 muestras por animación y deformación real medida. El guerrero usa 2.634 vértices, 7.488 índices, cuatro materiales y 41 muestras.
- **24 texturas únicas** coinciden por SHA256 con `PC.pck` y `pc2.pck` y se decodifican correctamente.
- ARM64/x86_64 compilados; **116 bibliotecas** con ABI, dependencias, alineación de 16 KiB y bytes del APK comprobados.
- Las 19 guardas de propiedad y recuperación de las pruebas de mundo siguen aprobadas.
- Instalación, interfaz, teclado y reanudación comprobados con el mismo APK. La prueba del mundo recibió el personaje real de una cuenta QA y comprobó el modelo y sus cambios de animación. El personaje, sus cachés, índice y cuenta se eliminaron mediante el protocolo normal y guardas de propiedad.
- Diez paquetes del APK y seis lecturas de la celda coinciden con Windows. El hash y las estadísticas del modelo físico coinciden con la exportación del SDK. La captura revisada está en `verificacion/hito-07-personaje.png`; el informe completo, en `verificacion/hito-07.json`.

El diagnóstico `world-state.json` incluye carga del modelo, hash, raza, geometría, cantidad de muestras, dibujos y cambios de muestra, sin nombres ni claves de sesión. La opción `--verify-character` exige observar cambios reales de muestra antes de aceptar la prueba.

## Reconstruir

```powershell
# Requiere los recursos originales sueltos y el SDK Windows incluido.
python -B proyecto-multiplataforma/herramientas/model_converter7/export_models.py
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py android --apk --server-host 192.168.0.7 --auth-port 11000 --game-port 11011
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/export_model_bundle.py
```

El conversor guarda `build/model-assets/`. Una copia nueva puede extraer el ZIP de modelos en `dependencias/modelos-android/`; `--model-root RUTA` permite elegir otra ubicación. Para compilar Android desde la entrega no hace falta volver a ejecutar el conversor. Regenerarlo requiere el SDK y los recursos originales completos, no solo las muestras pequeñas.

El APK incluye los ocho paquetes anteriores y `PC.pck`/`pc2.pck`, además de los modelos convertidos. Continúan Java 21, SDK android-34, NDK r27d, build-tools 34.0.0 y D8 36.1.0. La clave local de firma no se exporta.

## Repetir la prueba física

Con el servidor local funcionando y el teléfono autorizado, desbloqueado y con nuestra app visible:

```powershell
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --android-only --verify-character
```

`herramientas/Verificar Android 07.cmd` permite ejecutar esos mismos comandos desde Windows. Instala nuestra app, prueba la interfaz y crea un personaje ordinario temporal para comprobar el modelo y su animación; después lo elimina por el protocolo normal, incluidas sus cachés. El archivo CMD no se ejecutó durante esta sesión: se ejecutaron directamente los comandos Python. Inicio durante una sesión de mundo queda sin prueba física adicional; Volver sí se comprobó.

Si la prueba se interrumpe y el informe indica limpieza pendiente, conserva `build/resultado-world-live-android.json` y usa la recuperación de propiedad descrita en el hito 06:

```powershell
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --recover proyecto-multiplataforma/build/resultado-world-live-android.json
```

La entrega verificada está en `entregas/hito-07/`: fuentes, recursos, modelos portables y dependencia CPython reutilizada del hito 03. Extrae los cuatro ZIP conservando sus rutas. La siguiente fase es incorporar animaciones de movimiento, interacción y apariencia equipada, además de mejorar los materiales y objetos del mapa.
