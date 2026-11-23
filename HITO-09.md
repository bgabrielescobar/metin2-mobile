# Hito 09 — terreno vecino y cruce de celdas

Versión **0.9.0 instalada y verificada el 31 de octubre de 2026**, en SM-S731B, ARM64/API 36. Carga una ventana de hasta nueve celdas originales y la actualiza al cruzar sus límites sin cerrar la sesión. La versión anterior permanece documentada en HITO-08.md.

## Cambio

El personaje, la cámara y las rutas usan coordenadas relativas al mapa completo. Los vértices originales conservan sus coordenadas de celda; al subirlos a GPU se añade su posición dentro del mapa. Todas las celdas se dibujan con la misma cámara y se limpia la profundidad una sola vez.

La ventana habitual es de 3 × 3 celdas. Al entrar en la celda vecina se conservan los datos y texturas compartidos, se cargan los vecinos nuevos y se retiran los que salen de la ventana. En los bordes exteriores del mapa hay menos celdas. Las tres ciudades iniciales tienen dimensiones originales de 4 × 5 celdas.

La navegación cruza los límites entre celdas y respeta los atributos originales de bloqueo, sin cortar esquinas. La altura y el rayo del toque consultan las celdas cargadas. Los paquetes de movimiento siguen enviando posiciones globales alcanzadas; cruzar una celda no requiere volver a iniciar sesión.

La carga CPU y la actualización GPU se validan antes de sustituir los datos anteriores. Cada componente limita su terreno a 64 MiB; una ventana tiene como máximo nueve celdas. El renderer solo sube nuevas celdas y conserva los buffers de las que siguen presentes. Las búsquedas de destinos automáticos de prueba se ejecutan únicamente con el puente QA privado habilitado, con un intento por posición estable.

## Código

| Archivo | Función |
|---|---|
| `compartido/src/TerrainScene.cpp` | Ventana, reutilización CPU, altura, raycast y A* entre celdas |
| `compartido/tests/terrain_scene_test.cpp` | Cruces, bordes, conservación de buffers y fallos atómicos |
| `plataformas/android/TerrainView.cpp` | Caché GPU y dibujo de varias celdas |
| `plataformas/android/GameResources.cpp` | Coordenadas del mapa y actualización al caminar |
| `herramientas/world_live_smoke.py` | Prueba física de cruce y confirmación independiente del servidor |

## Verificación

Pasaron 19 contratos CTest, incluidos los casos sintéticos y la lectura de las tres ciudades originales, y 38 comprobaciones QA con mocks. ARM64 y x86_64 compilan. Los 24 clips, 49 archivos de modelos, 96 recursos fuente y 24 texturas conservan sus hashes originales. Las 116 bibliotecas ELF del APK se verifican por ABI, dependencias, alineación de 16 KiB y bytes empaquetados.

La prueba `--verify-streaming` exige observar caminar, llegada, STOP, cambio de celda, revisión nueva de la ventana y reutilización de caché GPU. Comprueba que la ventana CPU y GPU coinciden, que tiene como máximo nueve celdas y que no se recargaron todas sus texturas. Después de regresar al acceso, otra sesión selecciona el personaje y lee un MAIN nuevo del servidor para confirmar la posición final. Los datos predichos o enviados no cuentan como aceptación.

La prueba utiliza una cuenta ordinaria temporal y elimina su personaje por el protocolo normal antes de retirar la cuenta y su índice. Si falla el acceso, conserva únicamente estados y contadores de diagnóstico; no conserva texto escrito ni credenciales.

La prueba física pasó de la celda (1,2) a (2,2) de Shinsoo. Conservó seis celdas y cargó tres nuevas, retirando otras tres; la ventana final mantuvo nueve celdas. La ruta recorrió 1.371,35 unidades y envió 49 MOVE más el STOP. Un MAIN de una sesión nueva devolvió exactamente (461050,954178), la posición final esperada. La cuenta, personaje, cachés, índice y marca QA quedaron retirados.

Se comprobaron los 50 recursos de mapa observados durante la prueba, correspondientes a doce celdas más atlas/configuración; 38 corresponden a la ventana final. Sus bytes coinciden con los PCK del APK. El terreno GPU final ocupó 6.562.080 bytes de geometría y 2.359.296 bytes de texturas. Captura revisada: `verificacion/hito-09-terreno.png`. Evidencia completa: `verificacion/hito-09.json`.

Un intento anterior agotó el tiempo de acceso antes de entrar al mundo, con limpieza correcta; la repetición con la compilación final pasó. La causa de ese primer tiempo de espera no quedó demostrada. La prueba física cubre un cruce y un dispositivo; las otras ciudades se comprobaron mediante contratos Windows.

## Reconstrucción y prueba

Desde la raíz `metin2-local`:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py android --apk --server-host 192.168.0.7 --auth-port 11000 --game-port 11011
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --android-only --verify-streaming --timeout 60
```

Usa la IPv4 LAN real del servidor y deja el teléfono autorizado, desbloqueado y con nuestra app visible. Para recuperar exclusivamente una prueba interrumpida con limpieza pendiente:

```powershell
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --recover proyecto-multiplataforma/build/resultado-world-live-android.json
```

Se reutilizan los modelos portables del hito 08 y CPython del hito 03. Sus ZIP se extraen junto a los nuevos fuentes y recursos conservando sus rutas. El servidor y el cliente jugable de PC no se reinician ni se despliegan al compilar esta base.

La entrega está en `entregas/hito-09/LEEME.md`. `herramientas/Verificar Android 09.cmd` agrupa instalación y cruce; en esta sesión se ejecutaron los comandos Python directamente, no ese CMD.

## Pendiente

El terreno todavía utiliza el minimapa como textura provisional. Faltan materiales por capas, edificios, vegetación, agua, los demás mapas y cambios de mapa completos. La carga de vecinos es síncrona; su optimización para evitar pausas queda pendiente.

Los NPC, enemigos y otros jugadores todavía no se dibujan. Se identificaron los paquetes y recursos originales de la vendedora y el lobo para la siguiente fase. Siguen pendientes combate, apariencia equipada, inventario real, misiones y demás sistemas móviles. La carrera y las otras siete clases aún requieren pruebas físicas.
