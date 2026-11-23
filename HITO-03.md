# Hito 03 — Python y diseño original del acceso

Prueba física realizada el 29 de octubre de 2026, en el teléfono SM-S731B. Resultado estructurado: `verificacion/hito-03.json`.

## Resultado

La base Android integra **CPython 3.14.10 real** para ARM64 y x86_64. Importa `uiScriptLocale.py` desde `root.pck`, carga `locale/es/locale_interface.txt` desde `locale.pck` y ejecuta `UIScript/LoginWindow.py` desde `uiscript.pck`. El diseño original produce un diccionario de **77 elementos**.

El renderizador presenta el panel `LoginBoard` de ese diccionario: imagen original, etiquetas «Nombre de usuario» y «Contraseña», y botones del juego. Las coordenadas y rutas de imágenes proceden del script. El panel se escala para el teléfono manteniendo sus proporciones; se conserva el fondo y el estilo original. El texto se rasteriza con FreeType y una fuente del sistema, como en el hito 02; se añadieron glifos latinos para las tildes y la ñ.

El menú permite ver el inventario de muestra y la nueva vista del acceso. «Salir», «Volver», Atrás y la navegación por foco funcionan. Se cancelan pulsaciones al perder foco o introducir otro dedo.

## Alcance actual

**Es una vista previa del diseño, todavía sin autenticación ni juego conectado.** Los campos de cuenta son de muestra y «Conectar» está inactivo. El controlador completo `intrologin.py`, la creación de cuentas, el teclado de texto y las funciones de red/UI del juego requieren la siguiente integración. Los scripts, datos y sistemas personalizados permanecen en el proyecto para esa fase.

La vista presenta el panel de acceso; no reproduce los estados del selector de servidores ni del teclado virtual del controlador. Tampoco ejecuta mapas, personajes o combate.

## Implementación

| Archivo | Función |
|---|---|
| `plataformas/android/PythonRuntime.cpp` | Configuración aislada del intérprete, módulos nativos mínimos, paquetes, conversión del diccionario y diagnóstico |
| `plataformas/android/PythonRuntime.h` | Modelo C++ del diseño, sin objetos Python prestados al renderizador |
| `python/bootstrap.py` | Importador desde paquetes, `pack_open`, contratos y ejecución del script original |
| `plataformas/android/GameResources.cpp` | Dibujo del panel a partir del modelo y navegación táctil/de foco |
| `herramientas/python_bundle.py` | Biblioteca estándar para el APK y exportación de la dependencia CPython local |
| `herramientas/verify_python_artifacts.py` | Comprobación de arquitectura, dependencias, alineación y bytes del APK |
| `herramientas/android_smoke.py` | Prueba física de recursos, Python, diseño, controles y reanudación |

El intérprete se inicia antes del bucle gráfico, vive durante la actividad y se finaliza al cerrarla. La actividad usa `singleTask` para mantener un único cliente. Las superficies EGL pueden destruirse y recuperarse sin reiniciar Python. Las llamadas se realizan desde el mismo hilo nativo.

El importador usa el lector `.pck` compartido con PC. La biblioteca estándar se incluye en un ZIP sin compresión interna para poder cargar `encodings` antes de importar `zlib`; el APK comprime ese ZIP. Las extensiones se instalan como bibliotecas nativas y se cargan desde el directorio del instalador Android. Se conservan los nombres de módulo al usar `ExtensionFileLoader`.

Los adaptadores implementan lectura real de paquetes, ruta de localización y registros. No se han añadido módulos vacíos para simular el resto del juego. El intérprete ignora las rutas del entorno y no escribe bytecode en los paquetes.

La conversión del diseño valida tipos, números finitos, dimensiones, cadenas sin NUL, profundidad y cantidad de elementos. El dibujo usa datos C++ propios; no guarda referencias a diccionarios Python en las texturas.

## Evidencia

| Comprobación | Resultado |
|---|---|
| ARM64 y x86_64 | Compilación NDK r27d correcta; ejecución física en ARM64 |
| Bibliotecas nativas | 58 por arquitectura; ABI correcto, dependencias presentes y todos los segmentos LOAD alineados a 16 KiB |
| APK | Firma v2/v3 verificada; bytes de cada biblioteca comparados con sus archivos de entrada |
| Python | Diez contratos: struct, JSON, matemáticas, zlib, SHA256, creación/cierre de socket, marshal y errores controlados |
| Diseño | Cuatro casos inválidos rechazados: raíz incorrecta, NUL, NaN y exceso de hijos |
| Scripts originales | Tres lecturas comparadas con los paquetes del mismo APK mediante el lector Windows |
| Recursos gráficos | 28 recursos, con bytes e imágenes RGBA iguales a los obtenidos en Windows |
| Paquetes | Cinco paquetes completos incluidos y comparados por SHA256 |
| Teléfono | SM-S731B, API 36, Xclipse 940 mediante ANGLE/Vulkan; captura de 2340×1080 |
| Ciclo de vida | Dos inicializaciones gráficas y una del intérprete durante Home/reanudación |
| Controles | Inventario, acceso, Salir, Volver, Atrás y selección por foco comprobados |
| Núcleo de PC | Ocho pruebas CTest aprobadas; las fuentes de producción de Windows no cambian en esta fase |
| Exportador | Nueve pruebas aprobadas y una omitida por falta de creación de junctions en el entorno restringido |

El contrato de sockets crea y cierra un socket; no se conecta al servidor ni demuestra autenticación. x86_64 está compilado y sus bibliotecas están verificadas; no se ejecutó en un teléfono x86_64.

Capturas del APK verificado: `verificacion/hito-03-inicio.png`, `verificacion/hito-03-acceso.png` y `verificacion/hito-03-reanudado.png`. Los registros y diagnósticos completos permanecen en `build/telefono/`.

## Reproducir y trasladar

La entrega está en `entregas/hito-03/`. En una carpeta nueva, extrae los fuentes, los recursos y la dependencia CPython, conservando su estructura. El ZIP de recursos incluye los cinco paquetes y ocho muestras originales verificadas para ejecutar los contratos del núcleo. Para disponer de todo el contenido del mundo, añade el contenido de referencia del hito 01 antes de extraer los recursos del hito 03.

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py android --apk
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
```

Si es necesario, añade `--sdk RUTA` y `--python-root RUTA` a las herramientas que los admiten. La dependencia exportada se detecta automáticamente en `proyecto-multiplataforma/dependencias/python-android/`. Conserva sus avisos de terceros. Los comandos de esta fase no instalan Python en Windows, no despliegan el ejecutable del cliente PC ni reinician el servidor.

El siguiente paso es portar el estado y los eventos del acceso, entrada de texto y transporte de red. Después se podrá conectar la interfaz con la autenticación real y avanzar a selección de personaje y mapas.
