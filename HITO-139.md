# Hito 139 · Interfaz móvil, cifras de daño, ataque al acercarse y arrastrar objetos

## Botones con imágenes originales

Habilidades, Personaje, Recoger, Inventario y Ajustes son ahora botones redondos con el arte original de la barra de tareas dentro del orbe metálico de los controles, con una etiqueta corta debajo:

| Botón | Imagen |
|---|---|
| Habilidades | `game/taskbar/mouse_button_skill_01.sub` |
| Personaje | `game/taskbar/character_button_01.sub` |
| Inventario | `game/taskbar/inventory_button_01.sub` |
| Ajustes | `game/taskbar/system_button_01.sub` |
| Recoger | `icon/item/money.tga` |

Habilidades y Personaje siguen debajo del panel de vida. Recoger, Inventario y Ajustes forman un grupo centrado abajo, respetando el área segura. Un borde dorado marca la ventana abierta o una recogida en curso. Los botones Ruta directa, Detener recorrido y los avisos inferiores suben para no solaparse.

## Cifras de daño originales

El daño usa las cifras de `Effect/ymir work/effect/affect/damagevalue`: amarillas al golpear (`target_N.dds`) y rojas al recibir (`damage_N.dds`). Los fallos usan las imágenes «Miss» originales. El golpe crítico usa cifras más grandes en tono dorado con la etiqueta «¡Crítico!». El bloqueo sigue con texto. Las cifras suben con una curva rápida que se frena, como el efecto original. Si faltan las imágenes, se usa el texto anterior. El APK incluye las 22 imágenes en `assets/damage/`.

## Posición del jugador al atacar

- Pulsar **Atacar** con un enemigo seleccionado fuera de alcance, o detrás de un obstáculo, traza la ruta hasta él y ataca al llegar («Acercándote para atacar»). Funciona con las cuatro clases y con el arco. El límite es de 18 m.
- El Guerrero solo se acerca si no tiene otro enemigo dentro del alcance de su espada. Si lo tiene, golpea como antes.
- Mantener pulsado Atacar sigue al objetivo si se aleja y continúa atacando.
- El acercamiento se detiene al 78 % del alcance (90 % con arco), no en el borde. Si la ruta termina dentro del alcance completo, también se da por llegado.
- El joystick sigue teniendo prioridad y cancela el acercamiento.

## Arrastrar objetos

En el inventario, mantén pulsado un objeto y deslízalo:

- Sobre una casilla: verde si cabe, rojo si no. Al soltar, el objeto se mueve allí. Los objetos de varias casillas conservan la fila por la que se agarraron.
- Sobre las pestañas 1 a 6: cambia de página para mover el objeto a otra.
- Sobre el panel de equipo: lo equipa en su ranura libre.
- Un objeto equipado se arrastra a la mochila para desequiparlo en esa casilla.
- Al soltar fuera, no ocurre nada. Un toque corto sigue seleccionando el objeto.

El icono flota sobre el dedo para que se vea. El servidor confirma cada movimiento.

## Verificación

Compilación arm64-v8a y x86_64 sin errores y 422 pruebas de Python superadas. La prueba en el Samsung queda pendiente.

[APK de Android 1.0.39](entregas/Metin2-Base-Android.apk)
