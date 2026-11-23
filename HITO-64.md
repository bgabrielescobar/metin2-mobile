# Android 0.64.0 — Golpe

El guerrero y la guerrera de doctrina mental pueden aprender **Golpe** con un punto en la tercera fila de **Habilidades**. Se activa con el tercer botón táctil, la tecla 3 o L2 del mando. Funciona con espadas de una mano y armas de dos manos. El juego toma al enemigo seleccionado o elige uno cercano y reajusta la distancia antes del ataque.

La habilidad usa el icono y la animación original de dos segundos. Las tres zonas frontales se abren a los 0,997567, 1,046229 y 1,090024 segundos. Cada zona dura 0,2 segundos. Las esferas de PC se proyectan sobre el suelo y se comparan con las posiciones interpoladas de los enemigos durante el ataque. Cada enemigo puede recibir un impacto por lanzamiento, aunque atraviese dos zonas. El límite es de ocho enemigos. El servidor calcula el daño y el coste de maná. La recarga parte de 15 segundos y se ajusta a la velocidad de lanzamiento.

Quedan por trasladar las partículas y la malla animada de la descarga original, y por probar la animación y los controles en el Samsung.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/strike_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/greatsword_skills_live_smoke.py --strike --timeout 60
```

## Verificación

La prueba cifrada confirmó el orden de las zonas, el impacto único en la intersección, la exclusión de enemigos fuera del área y el cierre de la última ventana. La LAN confirmó que Golpe se aprende con un punto, consume 67 de maná al nivel 1 y causa daño con la Guja +0. Los personajes y cuentas temporales se retiraron al terminar.

Se comprobaron seis recursos contra los paquetes de PC. Las 16 apariencias del guerrero y la guerrera admiten las 18 animaciones. La mayor ocupación del búfer de poses fue de 55,8 MiB del límite de 64 MiB.

Compilaron PC, ARM64 y x86_64. Pasaron las 71 pruebas de CTest y 421 pruebas de Python, con una omitida. La APK firmada suma cinco recursos y los 2.229 anteriores conservan el tamaño y CRC. [Informe de verificación](verificacion/hito-64.json).
