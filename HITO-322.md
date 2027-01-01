# Hito 322 · Efectos de nueve proyectiles remotos

[Avance estimado](AVANCE-PORT.md) **92 %** (+0). [Corrección y repetición de las pruebas](HITO-323.md).

## Jade 1.0.276 · código 378

[APK de ensayo para 192.168.0.3](build/qa322/Metin2-Base-Android.apk) · [APK para 192.168.0.8](entregas/Jade-1.0.276/Metin2-Base-Android.apk) · [Firmas y verificación](build/qa322/package.log).

La [preparación gráfica](plataformas/android/GameResources.cpp) agrupa ahora las capas de Tiro relámpago, Garra del relámpago, Nube tóxica y Flecha venenosa. Se añadieron estelas para Golpe espiritual, Orbe oscuro, Anular magia y las dos habilidades eléctricas. Se conservaron las estelas de veneno por grado y las dos del hito 320.

[El pase gráfico](plataformas/android/EffectPass.h) cuenta los envíos de dibujo a OpenGL ES. [El cliente](plataformas/android/DarkStrikeEffects.inc) registra por separado los efectos en vuelo, estelas e impactos de cada habilidad. Un envío confirma que el motor entregó geometría a la GPU. Una capa puede quedar oculta o fuera de cámara.

## Ensayo con cinco personajes

[El controlador](herramientas/volley_live_smoke.py) asigna arma, munición y doctrina a cuatro personajes de Windows. Cada uno apunta a un monstruo distinto y aprende su habilidad por el protocolo habitual. Android lanza un quinto ataque mediante controles táctiles automatizados en el emulador. Se exige confirmación de daño independiente del recuento visual, retirada de los cuatro disparos y limpieza de las cuentas temporales.

| Grupo | Habilidades de los cuatro atacantes | Máscara esperada |
| --- | --- | ---: |
| Magia | Golpe espiritual (80), Orbe oscuro (81), Anular magia (66) y Tiro relámpago (106) | 102 |
| Veneno y rayo | Nube tóxica (35), Flecha venenosa (50), Garra del relámpago (108) y Golpe oscuro (76) | 393 |
| Clásico | Dos Golpes oscuros (76) y dos Talismanes voladores (91) | 17 |

## Resultados y correcciones necesarias

- En la 1.0.275 pasaron [los cuatro ataques mágicos](build/qa322a/result.json). En [dos pruebas](build/qa322b/result.json) [de veneno y rayo](build/qa322c/result.json), Android registró tres impactos para cuatro disparos.
- En la 1.0.276 pasaron [magia](build/qa322d/result.json) y [el grupo clásico](build/qa322j/result.json). [El grupo de veneno y rayo](build/qa322e/result.json) confirmó cuatro disparos y daño de los atacantes. Las máscaras de vuelo y estela fueron 393, la de impacto 385. El bit 8 ausente corresponde a Garra del relámpago.
- En otros dos ensayos, [magia](build/qa322f/result.json) y [clásico](build/qa322g/result.json), el primer atacante no pudo iniciar la habilidad. Se acortó el intervalo entre elegir el enemigo y empezar el ataque, y se registró el desplazamiento de cada objetivo.
- La [siguiente prueba de veneno](build/qa322h/result.json) volvió a perder el impacto de la garra y omitió el dibujo de vuelo de Nube tóxica. El [registro de distancias](build/qa322h/shots.json) cubre hasta la salida del disparo. No permite determinar cuánto se movió el enemigo después. En [otra partida de magia](build/qa322i/result.json) se registraron los cuatro impactos y faltó el dibujo de vuelo de Golpe espiritual.

## Comprobaciones independientes

La [fuente de PC](../client-src/src/GameLib/FlyingInstance.cpp) comprueba la proximidad al objetivo a lo largo del segmento recorrido. El [recurso de la garra](herramientas/lightning_claw_effects.py) tiene velocidad 3000, radio de contacto 10 y trayectoria recta. Las [tres pruebas de recursos](build/qa322/resources.log) y las [144 pruebas de trayectoria estática](build/qa322/motion_test.log) pasaron. En la prueba de movimiento lateral, la garra recta salió de alcance y el disparo dirigido corrigió su trayectoria.

La [prueba de impacto](herramientas/android_qa/claw_impact_test.cpp) usa las texturas y pistas de la APK en una superficie aislada del emulador. Los cuatro grados produjeron píxeles visibles en [cuatro de cinco muestras](build/qa322/claw_test.log) de cada grado. La [comparación de capas](build/qa322/effect_test.log) también conservó los píxeles y el estado de OpenGL ES.

