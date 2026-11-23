# Hito 46 — Ir al objetivo de una misión

Abre **Personaje → Misiones**, pulsa **Objetivos** en una misión activa y elige **Ir al objetivo**. El servidor muestra los destinos de la etapa actual. Si la etapa ofrece un NPC, un grupo de monstruos o un lugar localizable en el mapa actual, Android sigue los puntos del recorrido con el movimiento normal del personaje.

El cliente comprueba el terreno y las colisiones antes de seguir cada tramo. Puede pedir hasta tres desvíos si encuentra un obstáculo. **Detener**, Atrás, la palanca y un nuevo destino tocado en el suelo devuelven el control manual. El recorrido también se cancela al recibir daño o al cambiar la etapa. Si el NPC de destino está visible y cerca al llegar, queda seleccionado para poder pulsar **Hablar**.

Los recorridos con portales muestran un aviso para que el jugador viaje al mapa del objetivo. El cambio automático entre mapas queda pendiente en Android.

## Compilación y prueba

Desde `proyecto-multiplataforma`:

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/quest_journal_live_smoke.py --route --timeout 45
```

La prueba cifrada comprueba la consulta de objetivos, los puntos con el identificador correcto, el reemplazo de una ruta tras un desvío y la confirmación de llegada. La prueba LAN usa un personaje temporal para pedir la ruta real de **La petición del Biólogo** en Shinsoo. Recibe los 69 puntos de paso, envía movimiento y parada en el tramo inicial y vuelve a entrar para verificar la posición guardada por el servidor. El personaje y la cuenta temporales se retiran al terminar.

Pasaron las compilaciones de PC y Android ARM64/x86_64, 70 pruebas del núcleo, 410 pruebas de Python con una omitida y la auditoría de 116 bibliotecas Android. Queda pendiente la prueba táctil, la llegada completa y la selección del NPC en el Samsung.
