# Android 0.62.0 — Pulso espiritual

**Pulso espiritual** se aprende con un punto en **Habilidades**, en la segunda fila de la doctrina mental. Se activa desde el segundo botón táctil, la tecla 2 o R1. Acepta espadas de una mano y armas de dos manos.

El personaje encara al objetivo y ajusta la distancia si hace falta. Pulso alcanza hasta cuatro enemigos en la zona frontal. Usa el tiempo de impacto de la animación original y solicita cada golpe una vez. La vida y el daño se actualizan con los datos que envía el servidor.

El icono procede del paquete original de PC. Los modelos del guerrero y la guerrera reproducen \`gigongcham\` con las pistas originales de cuerpo y arma. La zona de impacto usa la proyección horizontal de la esfera original sobre las posiciones interpoladas. Los efectos de partículas de Pulso y la prueba visual y táctil en el Samsung quedan pendientes.

## Comandos

Desde \`proyecto-multiplataforma\`.

\`\`\`powershell
python -B herramientas/pulse_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/greatsword_skills_live_smoke.py --pulse --timeout 60
\`\`\`

## Verificación

La LAN confirmó que se aprende con un punto, que consume 66 de maná al nivel 1 y que el servidor devuelve daño. Se enviaron tres impactos durante esa prueba con la Guja +0 y se eliminó el personaje temporal. La prueba cifrada cubrió el máximo de cuatro víctimas, los límites del área frontal y la recarga independiente de Giro.

Las 16 apariencias del guerrero admiten las 17 animaciones dentro del presupuesto gráfico. Compilaron PC, ARM64 y x86_64. Pasaron 70 pruebas de CTest y 421 de Python, con una omitida. La APK agrega cinco recursos y conserva los 2.217 anteriores. [Informe de verificación](verificacion/hito-62.json).
