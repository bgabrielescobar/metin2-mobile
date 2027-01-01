# Hito 275 · Torre Demoníaca

[APK 1.0.234](build/qa275/1.0.234.apk) · Código 336 · [Firma](build/qa275/apk-verify.log) · [Instalación](build/qa275/package.txt) · [Avance total](AVANCE-PORT.md) **73 %**

## Cómo jugar

En el templo, abre **Aventura → Torre**. Desde nivel 40, habla con el guardián, selecciona la conversación de la Torre y confirma «Entrar». En el primer piso pulsa «Ir hacia la piedra». Cuando la detectes, usa «Acercarse» y «Seleccionar». El botón de selección respeta el alcance del servidor. Usa el ataque normal para romper el Metin. Al llegar al segundo piso, vuelve a abrir la pestaña para ver el nuevo objetivo.

La guía identifica la sala por las coordenadas del personaje y muestra el objetivo previsto de cada uno de los nueve pisos. Los controles dependen de la sala, los actores que comunica el servidor y los objetos de la mochila. Las llaves, los cofres y el mapa requieren dos pulsaciones. El servidor decide cuándo se cumplen los objetivos.

## Evidencia de Android

Las dos pruebas finales empezaron en el templo junto al guardián 20348 con personajes temporales de nivel 40. Usaron el diálogo, el desplazamiento y el combate del cliente. El servidor original gestionó la aparición de enemigos y el traslado. No se forzó el cambio de piso.

- [Entrada y golpe](build/qa275/prueba.json). Llegada a (216500, 727000), selección confirmada del Metin de Dureza 8015 y daño del 100 % al 99 %. El personaje de ensayo llevaba salud, fuerza y defensa adicionales.
- [Ascenso](build/qa275/ascenso2.json). La piedra conservaba el 56 % de vida de intentos previos. El equipo temporal añadió 22 000 puntos de ataque y resistencias. Se enviaron 10 ataques y se recibieron 9 notificaciones de daño al objetivo. La misión trasladó al personaje a (217400, 704000). La guía reconoció el piso 2 y se mostró el siguiente enemigo.
- [Guardián](build/qa275/prueba/party-tower-temple.png) · [Confirmación](build/qa275/prueba/party-tower-confirm.png) · [Piso 1](build/qa275/prueba/party-tower-first.png) · [Golpe](build/qa275/prueba/party-tower-hit.png) · [Piso 2](build/qa275/ascenso2/party-tower-second.png).

Hubo derrotas antes de reforzar el equipo temporal. Esta prueba valida el flujo de la misión y el combate en el emulador x86_64 de 1 GB. La dificultad con un personaje normal sigue pendiente. [Limpieza](build/qa275/cleanup.txt) con cero cuentas, personajes y objetos.

## Recursos y pruebas

El empaquetador convierte 18 modelos originales de la Torre, incluidos cinco Metin, enemigos, jefes y el sello. El catálogo combinado tiene 87 modelos. La Torre dispone de 33 con mascotas, monturas y herrero. El límite gráfico de actores se mantiene en 64 MiB. Para los esqueletos se usa el centro medio del hueso de defensa durante el reposo, una aproximación estática. El rey usa la reacción de daño posterior disponible en su lista.

El cliente conserva la superficie de navegación para el movimiento y la selección. Una vez cargada la sala, muestra el suelo del modelo interior. Los saltos conocidos desde la Torre a los pisos 7 a 9 resuelven la superposición con el Valle sin cambiar la prioridad normal del atlas.

[9 pruebas nativas](build/qa275/native2.log) y [474 pruebas Python](build/qa275/final-tests.log) superadas. En el entorno aislado m2qa269 con los núcleos 1 y 3 se ejecutó [tower_live_smoke.py](herramientas/tower_live_smoke.py) con `--fight` y `--ascend`. Los informes de intentos anteriores a la última compilación quedan separados de las dos pruebas finales.

## Pendiente

Completar la limpieza del piso 2 y validar del 3 al 9 en Android, incluidos sellos, el objeto del piso 8, jefes y salida. Falta comparar con PC y probar en teléfono ARM64 físico. La cobertura de las áreas afectadas sigue en 3 de 4.

SHA-256 `b1927d2777a0b3d0e2bc023d1612f7100c01558d0e1fafcbcbfb93c9fcc87ddb`
