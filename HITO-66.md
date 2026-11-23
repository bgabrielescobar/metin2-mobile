# Android 0.66.0 — HUD original y ataque mantenido

El HUD usa la disposición horizontal de PC arriba a la izquierda, dentro del área segura. El nivel va a la izquierda, las barras de vida y maná al centro y las cuatro esferas de EXP a la derecha. Los marcos y las texturas proceden de la barra original.

Alrededor del botón grande de ataque aparecen solo las habilidades aprendidas de la doctrina activa. Se acomodan en el arco según cuántas haya. Las habilidades disponibles para aprender siguen en el panel de Habilidades.

El ataque normal empieza al tocar el botón. Si mantienes el dedo, el guerrero sigue encadenando los golpes de espada o guja en la dirección en que mira. Puedes orientar el siguiente golpe con la palanca. Soltar el botón deja terminar el golpe actual. Cada golpe resuelve su impacto contra el enemigo más cercano dentro del alcance frontal. Si el golpe no encuentra a nadie, continúa la animación y el cliente solo envía el movimiento del combo. El daño lo decide el servidor.

## Pruebas

La prueba cifrada cubre un golpe al aire, un impacto contra el enemigo frontal más cercano y un golpe en sentido contrario tras cambiar la orientación. También comprueba que el cliente no necesite seleccionar un objetivo, mantenga el tiempo de cada impacto y envíe un único ataque por golpe. Las pruebas de entrada verifican la pulsación inicial, que el combo deje de encadenarse al soltar, y que los espacios de habilidades ocultas permitan tocar el mundo.

La vista previa utiliza las coordenadas de la APK y los recursos de PC sobre una imagen del mapa. Muestra un personaje con dos habilidades aprendidas. Falta probar físicamente el ataque mantenido en el Samsung.

[Vista previa](verificacion/hito-66-controles.png) · [Informe de verificación](verificacion/hito-66.json).
