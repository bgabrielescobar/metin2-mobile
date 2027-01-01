# Android 0.61.0 — Habilidades con armas de dos manos

**Aura de espada** y **Giro de espada** funcionan con las armas de dos manos del guerrero y la guerrera. El cliente original de PC admite los tipos \`SWORD\` y \`TWO_HANDED\` para ambas habilidades y registra las mismas animaciones de cuerpo y arma. Android reutiliza \`geomgyeong\` y \`palbang\` para ambos tipos.

Giro de espada actualiza la ruta de acercamiento si el objetivo se aleja durante el recorrido. Tanto la comprobación para lanzar Giro como la selección de enemigos al impactar usan la posición actual interpolada. Si hay más de 12 enemigos dentro del radio, el objetivo seleccionado tiene prioridad. El momento y el radio originales del giro, el maná y la confirmación del daño se conservan.

## Comandos de verificación

Desde \`proyecto-multiplataforma\`.

\`\`\`powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/greatsword_skills_live_smoke.py --timeout 60
\`\`\`

## Resultado

La prueba LAN cargó la Guja +0 en un guerrero temporal y aprendió Aura y Giro mediante el comando normal de entrenamiento. El servidor confirmó el consumo de 110 de maná de Aura y un aumento de 6 puntos de ataque. Giro envió 12 impactos y el servidor confirmó un evento de daño positivo. La prueba usó una reserva de vida en el personaje temporal y limpió sus datos al terminar.

Las pruebas cifradas cubrieron ambas armas, el alcance según la posición interpolada y la prioridad del objetivo bajo el límite de 12 impactos. Pasaron 70 pruebas de CTest y 421 de Python, con una omitida. Compilaron PC, Android ARM64 y Android x86_64. Queda pendiente verificar los controles y las animaciones en el Samsung. [Informe de verificación](verificacion/hito-61.json).
