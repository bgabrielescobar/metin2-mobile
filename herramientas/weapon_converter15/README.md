# Conversión de armas y huesos de equipamiento

Herramienta offline para Windows/MSVC que utiliza el SDK Granny proporcionado con el cliente PC. Android recibe exclusivamente `M2MODEL` estático, `M2ATTACH` y texturas originales. Este conversor está separado del conversor histórico de cuerpo/actores para conservar sus dependencias y huellas.

Compila este directorio con CMake/MSVC x64 y ejecuta `herramientas/weapon_assets.py` desde `metin2-local`. La guía completa está en `HITO-15.md`. La dependencia generada queda en `build/weapon-assets-hito15`; el APK también puede reconstruirse con la dependencia ya exportada en `dependencias/armas-android`.

La opción `--attach modelo.gr2 hueso` recibe la malla original y un hueso existente del cuerpo. Se puede repetir para ambas manos. Muestrea `GrannyGetWorldPose4x4` con los mismos tiempos/duración de las poses del cuerpo. Produce una malla muestreada de auditoría, una malla estática de dos cuadros idénticos y una trayectoria `M2ATTACH`; solo la estática y las trayectorias necesarias se empaquetan. No escribe sobre GR2/MSM/MSA ni texturas originales.

`M2ATTACH` usa números little endian: ocho bytes `M2ATTACH`, versión uint32, cuadros uint32, manos uint32, FPS float32, duración float32 y reservado uint32 cero. Después, cada cuadro contiene una matriz de 16 float32 por mano en orden columna. El lector valida tamaño exacto, límites, valores finitos y forma afín; el cuerpo proporciona los cuadros adyacentes y la fracción para interpolar.

La geometría de auditoría permite comparar las poses horneadas con la malla transformada por esas matrices. Las texturas del paquete conservan sus bytes y sus nombres derivados de SHA256. Los modelos ausentes se enumeran explícitamente; no se sustituyen por dibujos o recursos inventados.
