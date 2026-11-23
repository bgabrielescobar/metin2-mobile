# Hito 143 · Ventanas con el arte original, arrastre al equipo y bolas de EXP más pequeñas

## Ventanas con el arte original de Metin2

El inventario y las pestañas **Estado** y **Habilidades** usan ahora las imágenes del cliente original:

| Elemento | Imagen original |
|---|---|
| Ventana | tablero de piedra (`pattern/board_*`) |
| Tarjetas interiores | `pattern/ThinBoard_*` |
| Botones | `public/xlarge_button_01/02/03`, estirados en tres partes para no deformar los extremos |
| Pestañas y páginas 1–6 | `game/windows/tab_button_large_01/02/03`. La activa es la piedra clara |
| Valores (atributos, estadísticas, buscador, puntos) | `public/parameter_slot_05` |
| Botón **+** de atributos | `game/windows/btn_bigplus_up/over/down` |
| Cerrar | `public/close_button_01/02/03` |
| Retrato | `game/windows/box_face` |
| Yang | `game/windows/money_icon` |
| Habilidades | iconos sobre `public/slot_base` |

Las vistas previas están en `build/hito143-previa/`.

## Arrastrar al equipo

Antes, al arrastrar un objeto sobre el panel de equipo, se teñía todo el panel y no se veía nada. Ahora:

- Solo se marca con un borde la ranura donde irá el objeto, aunque esté ocupada.
- Sobre el dedo aparece un aviso: «Equipar», «Cambiar equipo» o «No se puede equipar».

## Bolas de EXP

- Halo de 26 a 15 px y núcleo de 10 a 6 px.
- La cola tiene 3 muestras en vez de 5.
- La estrella de llegada mide de 22 a 46 px (antes de 38 a 80).

## Verificación

Compilación arm64-v8a y x86_64 sin avisos nuevos y 422 pruebas de Python superadas. La versión está fijada en 1.0.43. La prueba en el Samsung queda pendiente.

[APK de Android 1.0.43](entregas/Metin2-Base-Android.apk)
