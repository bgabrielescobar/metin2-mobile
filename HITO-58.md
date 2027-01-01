# Android 0.58.0 — Vetas de mineral

Jayang, Bokjung y Bakra incluyen las siete vetas del grupo de aparición 2002 de su servidor. Son diamante, madera fósil, cobre, plata, oro, jade y ébano.

Cada veta usa la malla y las texturas originales de PC. Las siete comparten el archivo de reposo de PC y conservan su nombre en español. El cliente recibe las apariciones del servidor y carga los modelos cercanos dentro del presupuesto de 64 MiB para actores.

Esta fase cubre la apariencia y la selección de las vetas. Quedan pendientes los efectos de partículas, la animación del pico, la prueba de extracción y la revisión visual y táctil en Samsung.

## Compilación y pruebas

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_recursos_mobs.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/black_wind_live_smoke.py --jayang-veins --timeout 45
python -B herramientas/black_wind_live_smoke.py --bokjung-veins --timeout 45
python -B herramientas/black_wind_live_smoke.py --bakra-veins --timeout 45
python -B herramientas/black_wind_live_smoke.py --metins --timeout 45
```

Las comprobaciones en LAN buscan vetas que ya estén presentes en el servidor. Los personajes de prueba se colocan cerca de puntos de aparición registrados en el mapa. La aparición y desaparición de las vetas se rige por los temporizadores originales. El modo de vetas confirma la selección sin una barra de vida. El modo de Metin sigue comprobando la vida enviada por el servidor.

Para regenerar los modelos usa el conversor de Granny ya compilado. Valida la salida mediante `actor_models.actor_files`, copia las entradas que devuelve a `dependencias/actores-combate` y actualiza los nombres con `python -B herramientas/target_labels.py`.

```powershell
python -B herramientas/actor_converter10/export_actors.py --combat --expanded --city2-npcs --black-wind --savages --white-oath --metins --regional-npcs --ore-veins --output build/hito58/actores
```

## Resultado

La prueba cifrada local recibió una veta de jade, comprobó que podía seleccionarse con su nombre y sin barra de vida, y confirmó que el cliente limpiaba el objetivo al desaparecer la veta. En la LAN se entró a los tres mapas. El servidor no anunció vetas activas en los puntos probados. La regresión del Metin de Celos sí confirmó el objetivo y su vida del 100 %. Se retiraron las cuatro cuentas y sus personajes temporales.

Compilaron PC y Android para ARM64 y x86_64. Pasaron 70 pruebas del núcleo y 419 de Python, con una omitida. La APK firmada contiene 2.201 recursos. Se verificaron 618 entradas de los paquetes originales y 116 bibliotecas Android. [Informe de verificación](verificacion/hito-58.json).
