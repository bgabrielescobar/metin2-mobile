# Hito 141 · Presentación, selección de personaje, destino, daño animado y correcciones

## Presentación e inicio de sesión

- El título de texto se sustituye por el **logotipo original** «Metin 2» (`intro/login/metin2_logo_1.sub` y `metin2_logo_2.sub`), con un brillo suave que late.
- El fondo hace un acercamiento lento y tiene viñeta en los bordes. Unas brasas cálidas suben por la pantalla.
- La pantalla «Entrando al mundo» muestra el logotipo, puntos animados y tres cuentas que laten.

## Selección de personaje

- El logotipo aparece arriba, con el título y una línea dorada.
- Cada personaje está sobre un pedestal con el anillo y el destello originales del clic. El elegido brilla más.
- El elegido tiene una tarjeta enmarcada con su nombre y la línea «Clase · Nivel», por ejemplo «Guerrero · Nivel 7».
- Las flechas «<» y «>» se sustituyen por las espadas de dragón originales (`intro/select/dragon_*_button`).
- El fondo también tiene acercamiento lento, viñeta y brasas.

## Punto de destino

Al tocar el suelo, el destino usa el arte original del clic (`effect/etc/click`):

- Un anillo giratorio y un destello radial sobre el suelo que aparecen con un pequeño rebote.
- Una doble flecha que bota encima del punto.
- Al llegar, el anillo se abre y se desvanece en dorado.
- Se oculta si un obstáculo lo tapa.

## Bolas de EXP y daño

- Las bolas de EXP brillan menos: halo un 40 % más tenue y más pequeño, núcleo y estrella de llegada más suaves.
- El daño entra con rebote: crece del 35 % al tamaño completo con un ligero exceso y aparece en 60 ms.
- Las cifras se abren en abanico, alternando a izquierda y derecha, para no taparse.
- Los críticos tiemblan brevemente al aparecer.

## Correcciones

- **Barra de EXP**:
  - Es más alta y el texto ya no queda aplastado.
  - Ya no se vacía con animación cuando la EXP baja o cambias de nivel: salta al valor real.
  - El destello queda dentro de la barra.
- **Arrastrar objetos**:
  - El destino es ahora la casilla bajo el dedo. Antes era la de encima, y por eso se rechazaban los movimientos.
  - El contorno del destino se dibuja sobre el icono.
  - Soltar un equipo en su ranura ocupada lo intercambia, igual que el clic derecho en PC. El servidor valida la clase.
  - Para cambiar de página hay que mantener el dedo 0,3 s sobre la pestaña, para no saltar de página sin querer.
  - El icono arrastrado ya no desaparece al cambiar de página.
  - Mientras el servidor confirma, el objeto se ve en su destino y no en la casilla de origen.

Nota: la X roja de algunos escudos (por ejemplo, 13180) es `icon/item/dummy.tga` en los datos originales. El cliente de PC la muestra igual.

## Verificación

- Compilación arm64-v8a y x86_64 sin avisos nuevos.
- 422 pruebas de Python superadas, con la versión fijada en 1.0.41.
- La prueba en el Samsung queda pendiente.

[APK de Android 1.0.41](entregas/Metin2-Base-Android.apk)
