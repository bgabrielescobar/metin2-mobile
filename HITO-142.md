# Hito 142 · Cierre al usar habilidades, ventana de personaje con pestañas e inventario táctil

## Cierre del juego al usar habilidades

El registro de cierres del Samsung mostraba `std::out_of_range: map::at: key not found` en `DrawTarget`. La barra de vida del objetivo pedía las imágenes `gauge_red`, `gauge_slot_left`, `gauge_slot_center` y `gauge_slot_right`, que nunca se cargaban. El juego se cerraba en cuanto el servidor enviaba la vida del monstruo, lo que ocurre al golpearlo con habilidades.

- Las cuatro imágenes (`pattern/gauge_*.tga`) se cargan al iniciar.
- Una imagen de interfaz que falte ya no cierra el juego: se omite y se registra una vez en el log (`missing UI sprite`).

## Personaje y Habilidades en una sola ventana

- Un único botón **Personaje** abre una ventana de 700×560 con dos pestañas: **Estado** y **Habilidades**.
- **Estado**:
  - Retrato en el orbe metálico, nombre, clase y nivel, y barra de EXP.
  - Puntos disponibles resaltados cuando hay alguno.
  - Atributos (Vitalidad, Inteligencia, Fuerza, Destreza) en filas con un botón redondo **+** de 50 px.
  - Tarjeta «Estado del personaje» con 9 valores en filas alternas.
  - Botón **Misiones**.
- **Habilidades**:
  - Barra de maná y contador de puntos de habilidad.
  - Una tarjeta por habilidad: icono, nombre, nivel, coste de maná, estado y botones grandes **Usar** y **Mejorar +1**. Los botones se desactivan cuando no se pueden usar.
- La ventana usa el mismo estilo que el HUD: panel oscuro redondeado, borde dorado y botones tipo píldora.

## Inventario

- Ventana de 860×700 centrada en el área segura.
- **Izquierda**: interruptor Equipo/Equipo especial, filtro, panel de equipo más grande (×1,72), tarjeta del objeto seleccionado con **Comparar**, y seis acciones de 120×44 en dos filas.
- **Derecha**: pestañas de página de 62×46 y una cuadrícula de 5×9 con casillas de 56 px (antes 44 px).
- El buscador es más ancho y la **X** de cierre es redonda y mide 52 px.
- Las acciones que no aplican al objeto seleccionado se ven desactivadas.
- Hay una pista para arrastrar objetos cuando no hay ninguno seleccionado.

## Verificación

Compilación arm64-v8a y x86_64 sin avisos nuevos y 422 pruebas de Python superadas. La versión está fijada en 1.0.42. La prueba en el Samsung queda pendiente.

[APK de Android 1.0.42](entregas/Metin2-Base-Android.apk)
