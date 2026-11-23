# Hito 16 — apariencia de armaduras, Android 0.16.0

**Instalado y verificado en Samsung SM-S731B, ARM64/API 36, a 2340 × 1080.**
Código de versión 17. Se ha compilado el cliente completo de PC y Android
ARM64/x86_64. Pasaron los 27 contratos del núcleo, incluidos los 180 clips de
armaduras, y 102 comprobaciones Python. Las 116 bibliotecas ELF, doce PCK y
158 texturas de armaduras están auditados. Se revisaron seis capturas del APK
exacto. La certificación está en `verificacion/hito-16.json`, con
`physical_armor_verified: true`; el hito 15 conserva su registro histórico.

## Comportamiento implementado

La apariencia del personaje local cambia al recibir una armadura equipada en
la casilla 270. Al retirarla vuelve a la forma base. Se utiliza `VALUE3` del
prototipo y la declaración `ShapeIndex` del MSM, igual que el cliente PC. Los
controles de equipar/desequipar y los recursos de interfaz existentes se
conservan; no se añaden botones.

El catálogo contiene **544 objetos, 60 geometrías, 136 apariencias y 158
texturas originales**. Cada geometría tiene idle/walk/run, 180 clips en total.
Las mejoras que comparten apariencia reutilizan el mismo modelo. Las variantes
de color utilizan mapas de materiales, incluidas las texturas adicionales de
capas del sura. El cabello base se mantiene.

Las mallas de armadura y cabello se enlazan al esqueleto base original mediante
el SDK Granny suministrado. Se conservan los clips generales originales, sus
15 muestras por segundo y sus duraciones. El arma sigue tomando la muestra
del cuerpo, conservando la sincronización. Android utiliza el lector de
modelos compartido; no ejecuta el conversor ni el SDK Granny.

Al cambiar de forma se prepara un conjunto temporal de clips y texturas. Solo
después de que todos carguen correctamente se intercambia con el modelo
visible, liberando el anterior. No se recargan archivos en cada cuadro ni se
anticipa la aceptación del servidor. Una apariencia ausente usa el cuerpo base
y queda marcada como no soportada en el diagnóstico.

La opacidad se obtiene de los materiales Granny siguiendo
`CGrannyMaterial::Create`: mapa de opacidad/material Blend frente a difuso
opaco. El alfa del difuso puede guardar brillo. La primera revisión visual
detectó huecos por tratarlo como transparencia; el renderizador se corrigió
para aplicar la clasificación por rango de material, también al recuperar
el contexto gráfico. Las texturas originales permanecen intactas.

## Base PC y Android

`herramientas/build.py pc` compiló `UserInterface`, `PackMaker` y el adaptador
de paquetes del cliente PC. El adaptador contrastó `game.py` con el paquete
original. `build.py core` ejecutó los 27 contratos en Windows. El mismo lector
portable de modelos y sus dependencias se compilan para Android.

Esto mantiene una base fuente compartida con compilaciones para ambas
plataformas. El cliente de PC conserva su interfaz/renderizador originales y
Android su capa GLES/táctil; todavía no existe una única interfaz compilable
sin adaptación en ambos sistemas. Esta fase no reemplaza el ejecutable de PC
instalado ni cambia el servidor.

## Comandos, desde metin2-local

```powershell
# Regeneración opcional de recursos, requiere el SDK original de este entorno.
& 'C:\BuildTools2022\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' -S proyecto-multiplataforma/herramientas/armor_converter16 -B proyecto-multiplataforma/build/armor-export16 -G 'Visual Studio 17 2022' -A x64
& 'C:\BuildTools2022\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build proyecto-multiplataforma/build/armor-export16 --config Release
python -B proyecto-multiplataforma/herramientas/armor_assets.py

# Compilaciones y comprobaciones.
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py pc
python -B proyecto-multiplataforma/herramientas/build.py android --apk
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py

# Prueba física: teléfono conectado/desbloqueado y servidor LAN activo.
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/armors_live_smoke.py
```

La prueba física preparada crea dos personajes normales temporales propios.
Con el cofre real obtiene espada/armadura +5, equipa/retira/reequipa ambas,
observa caminar, comprueba una nueva entrada después de pasar al fondo y
contrasta todos los objetos y Yang por una sesión nueva del protocolo. Utiliza
las guardas y limpieza por borrado normal de las fases anteriores. El personaje
NPC recién creado recibe únicamente los 10000 Yang de la fixture existente;
no se alteran personajes del usuario.

El recorrido final confirmó ocho operaciones: sincronización, apertura del
cofre y tres movimientos de cada pieza —equipar/retirar/reequipar—, con cero
rechazos y cero tiempos agotados. Espada +5 en 274 y armadura +5 en 270, forma
3 con geometría distinta del cuerpo base. Dos nuevas entradas desde el
teléfono volvieron a dibujar ambas piezas; una de ellas siguió al cierre de
sesión por pasar al fondo. Una sesión nueva de protocolo contrastó los siete
objetos, cantidades, seis sockets/siete atributos, 10000 Yang y 90 casillas,
rango 0. Se retiraron ambas cuentas, personajes, objetos, índices y cachés por
el protocolo normal, y se eliminó la marca QA.

Las capturas revisadas muestran aspecto base, armadura equipada, retirada,
caminata con ambas piezas, nueva entrada tras el fondo y estado final. Para
caminar se usa la primera captura del evento sincronizado de arma/cuerpo:
la captura consecutiva ya podía quedar tapada por la tienda. La primera
ejecución encontró el fallo de opacidad y una lectura demasiado temprana de la
apariencia al volver a entrar; ambas se corrigieron, y sus fixtures también
se limpiaron antes de repetir la prueba completa con el APK final.

El auditor `verificar_armaduras_entrega.py --capturas-revisadas` certifica esta
versión después de comprobar las evidencias y capturas. Sin esa opción registra
explícitamente `compiled-awaiting-device`; no reutiliza otra prueba física.

## Entrega y límites

La guía `entregas/hito-16/LEEME.md` identifica fuentes, APK y seis dependencias
mediante SHA256. La dependencia nueva `armaduras-android` contiene 339 archivos,
unos 359 MB sin comprimir; añade aproximadamente 210 MB al APK por las poses
muestreadas. Solo la apariencia actual reside en memoria gráfica. Optimizar
estos datos o sustituirlos por animación esquelética en GPU queda pendiente.

Hay 72 combinaciones raza/forma ausentes: 16 no tienen declaración en su clase,
ocho carecen del modelo y 48 de alguna textura original local. Están enumeradas
en el manifiesto, sin inventar recursos. Se excluyen formas de transformación
100–103. No se implementan disfraces, otros peinados, equipo remoto, monturas,
brillos de refinamiento ni posturas/ataques específicos. Siguen pendientes
combate y materiales/objetos completos del mundo. Solo el guerrero masculino y
su equipo inicial +5 recibieron revisión visual en hardware; las demás
combinaciones se comprueban por los lectores y datos originales.
