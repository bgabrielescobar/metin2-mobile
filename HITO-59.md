# Android 0.59.0 — Persecución y primer golpe

Al perseguir, los mobs del servidor envían `FUNC_WAIT` con destino y duración. El cliente interpreta ese mensaje como un desplazamiento del mob, dibuja sus posiciones intermedias y usa la caminata o carrera del modelo original. Cuando llega un ataque pendiente, el golpe empieza al final de la aproximación. Un ataque cercano que llega sin un desplazamiento anterior puede usar una transición corta hacia la posición anunciada.

Al tocar Atacar, el personaje sigue al objetivo si se aleja de la ruta prevista. Conserva la colisión del terreno y vuelve a calcular el camino durante el acercamiento. Al entrar en alcance, se detiene e inicia la primera animación. El cliente verifica el alcance contra la posición actual que interpola para el enemigo. El daño y la vida siguen confirmándose con los mensajes del servidor.

La animación del ataque básico del personaje está implementada para el guerrero con espada de una mano.

## Comprobación

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/mob_chase_live_smoke.py --site east --timeout 50
```

La prueba cifrada del núcleo comprueba el movimiento intermedio, el orden de carrera y ataque y el alcance del primer golpe contra un enemigo cuyo destino está más lejos. En la LAN, un Tigre Blanco recorrió posiciones intermedias y ejecutó el ataque después de acercarse. El servidor envió un evento de daño y la vida del personaje temporal pasó de 760 a 510. En el punto inicial del norte solo se observó movimiento del mob. Se eliminaron las dos cuentas y sus personajes.

El acercamiento del jugador compiló para Android. Queda por probar en el Samsung con los controles táctiles y revisar la transición en pantalla.

Pasaron 70 pruebas del núcleo y 419 de Python, con una omitida. Compilaron PC, ARM64 y x86_64. La APK firmada conserva las 2.201 entradas de recursos. [Informe de verificación](verificacion/hito-59.json).
