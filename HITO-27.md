# Hito 27 — Niebla ambiental original, Android 0.27.0

La niebla de las tres ciudades iniciales se extrae de sus propios archivos A1/B1/C1. Se conserva el color original y se reproduce la niebla exponencial por vértice del cliente PC: visibilidad `exp(-densidad * distancia frontal a la cámara)`. A1 y C1 usan densidad 0.000036; B1 usa 0.000024 y un color más claro. Se utiliza el índice 0 predeterminado de `PythonSystem.cpp` y la tabla real de `MapManager.cpp`; el comentario de esa tabla enumera las densidades en sentido contrario a sus valores.

El terreno, los NPC, los enemigos, el personaje y su arma equipada comparten la misma fórmula y los mismos parámetros. El cielo y las partículas aditivas mantienen la niebla desactivada. Se conserva el alfa de los recortes de las texturas; la interfaz no recibe niebla. No cambia el descarte de actores ni la carga de celdas. La niebla suaviza la distancia, pero no amplía el mundo cargado ni oculta por completo todos sus bordes.

Los recursos y las funciones matemáticas viven en el núcleo C++ compartido. Los dos renderers GLES utilizan un único fragmento común de shader; Windows conserva su renderer original. Las compilaciones no reemplazan el cliente PC instalado ni el servidor. El color y la densidad se vuelven a cargar al entrar y al recuperar el contexto gráfico; al salir se vacían los contadores y la configuración de la sesión.

Para apreciar la distancia, arrastra hacia arriba sobre una zona libre del mundo. Se conservan el giro, la pinza de zoom y el cielo con nubes del hito 26. Esta fase no añade botones ni imágenes nuevas.

Pruebas de entrega: 47 contratos compartidos, 173 comprobaciones Python y once contratos nativos en el Samsung con los tres recursos originales. PC y ambas arquitecturas Android compilan. Se auditan seis fuentes de niebla contra sus paquetes PCK, el contenido del APK y 116 bibliotecas ELF. La prueba LAN comprueba los parámetros originales, los dibujados de terreno/actores/cuerpo/arma, horizonte, giro, zoom, segunda entrada y combate real. Las dos cuentas QA se retiran al terminar. Los resultados y las siete capturas revisadas están en `verificacion/hito-27.json`.

Un primer intento se detuvo antes de evaluar los enemigos al detectar movimiento del personaje. Se retiraron sus dos cuentas y se añadió un diagnóstico de los contadores de entrada, conservando la guarda existente. La repetición completa pasó y retiró también sus dos cuentas. No se estableció la causa del movimiento del primer intento; el resumen queda registrado en la verificación para seguimiento. La prueba visual de esta entrega cubre Shinsoo; los tres entornos pasan los lectores nativos. La variante de niebla lineal radial de otros mapas queda fuera de esta fase.

Reconstrucción desde esta carpeta:

```powershell
python -B herramientas/fog_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_niebla.py
python -B herramientas/verificar_recursos_cielo.py
python -B herramientas/verificar_recursos_mobs.py
python -B herramientas/verificar_recursos_efectos.py
python -B herramientas/verificar_recursos_giro.py
python -B herramientas/verificar_recursos_habilidades.py
python -B herramientas/verificar_recursos_combo.py
python -B herramientas/verify_python_artifacts.py
python -B herramientas/android_smoke.py --install --exercise
python -B herramientas/fog_live_smoke.py
python -B herramientas/fog_native_smoke.py
python -B herramientas/verificar_hito27.py --capturas-revisadas
python -B herramientas/entregar_hito27.py
```

El servidor local debe estar iniciado y el teléfono visible para la prueba LAN. Después del smoke de Android, abre de nuevo la aplicación antes de ejecutar la prueba LAN. Si una prueba se interrumpe, recupera únicamente sus cuentas temporales con `python -B herramientas/fog_live_smoke.py --recover build/resultado-world-live-android.json`.

Las fuentes incluyen `dependencias/niebla-android` y `dependencias/cielos-android`; reconstruir no exige exportar otra vez esos recursos. La exportación sí necesita los recursos originales y el lector PCK ya compilado. Se reutilizan las seis dependencias históricas indicadas en el recibo de entrega. SDK y compiladores se instalan aparte.

Siguen pendientes en el entorno: iluminación original completa, edificios, vegetación, agua, otros mapas, destello solar y transiciones de día/noche. El port del resto del juego conserva los pendientes descritos en los hitos anteriores.
