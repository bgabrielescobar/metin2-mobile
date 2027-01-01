# Hito 276 · Torre Demoníaca hasta las siete piedras

[APK 1.0.235](build/qa277/1.0.235.apk) · Código 337 · [Firma](build/qa276/apk-verify.log) · [Instalación](build/qa276/package.txt) · [Avance total](AVANCE-PORT.md) **73 %**

SHA-256 `2b4ed4948471efa1797399807c5a4f8acba837833a5f9dd09f6d7bed5688f085`

## Aventura → Torre

La guía indica la distancia y cuenta los hostiles visibles. Los enemigos fuera del alcance de visión pueden seguir vivos. Buscar recorre cuatro destinos por planta desde el piso 2. En los pisos 3, 5, 6, 8 y 9 se puede alternar entre enemigo cercano y prioridad de misión. La guía toma en cuenta las llaves de la mochila en los pisos 5 y 8. Se agregó al catálogo el modelo 1041 del piso 9.

## Prueba en Android

[Informe](build/qa276/ascenso.json) · [Impactos](build/qa276/ascenso.log) · [Limpieza](build/qa276/cleanup.txt)

1. Entrada por el guardián y destrucción de la piedra 8015.
2. [Segundo piso](build/qa276/ascenso/party-tower-pack.png). Se despejó el grupo y el servidor trasladó al personaje a 218200, 680300.
3. [Rey Demonio](build/qa276/ascenso/party-tower-king.png). La guía seleccionó primero al 1091. Tras derrotarlo y despejar la sala, el servidor trasladó al personaje a 241700, 728500.
4. [Siete piedras](build/qa276/ascenso/party-tower-seven.png). Se rompió la 8016 y la guía detectó siete hostiles con la 8017 como siguiente objetivo. El ensayo termina aquí.

La APK incluye x86_64 y ARM64. Se ejecutó en el emulador x86_64 de 1 GB con un personaje desechable de nivel 40, salud, defensa, resistencias, ataque, críticos, penetración y daño contra monstruos reforzados. El ensayo de herramientas/tower_live_smoke.py con --rooms requiere el entorno desechable m2qa269 y se realizó con el núcleo de Torre en channels/qa276. Solo en su copia local de data/dungeon se usó una línea en deviltower2_regen.txt y otra en deviltower3_regen.txt respectivamente.

```
ga 130 384 2 2 0 0 0s 100 1 1001
ga 155 165 2 2 0 0 0s 100 1 1024
```

Se mantuvieron las misiones y los traslados del servidor. [9 pruebas nativas](build/qa276/native.log) y [474 pruebas de herramientas](build/qa276/regression.log) superadas. Los 32 destinos se comprobaron por pertenencia a su planta. Falta recorrerlos todos.

## Pendientes

En dos ensayos con el grupo 1024 en 138, 147, los empujones llevaron al personaje al borde de la sala. [La cámara quedó obstruida](build/qa276/duelo/party-tower-timeout.png) y [los ataques dejaron de registrar daño](build/qa276/duelo.log). La causa sigue abierta. La recolocación del grupo en la prueba permitió avanzar. Falta repetir con las oleadas originales, identificar la piedra verdadera, completar los pisos 5 a 9 y contrastar el resultado con PC y un teléfono ARM64.
