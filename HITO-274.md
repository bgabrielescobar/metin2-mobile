# Hito 274 · Recompensas de la Torre y mejoras de misión

[APK 1.0.233](build/qa274/1.0.233.apk) · Código 335 · [Firma](build/qa274/apk-verify.log) · [Instalación](build/qa274/package.txt) · [Avance total](AVANCE-PORT.md) **73 %**

## Aventura → Taller → Herrero

Guarda la pieza en la mochila y acércate al herrero que corresponda. Selecciona la pieza y pulsa «Consultar coste». La consulta y la cancelación conservan la recompensa. Pulsa «Mejorar ahora» para gastar el intento. La opción queda oculta si falta algún material o Yang.

- **Torre Demoníaca**. El Taller reconoce al armero, al herrero de armaduras y al joyero. Solo admite las familias de mejora de 1 a 499. La recompensa permite un intento sin materiales. La probabilidad incluye los 10 puntos adicionales del servidor local, con un máximo del 100 %. El servidor decide si hay una oportunidad activa.
- **Misión de nivel 7**. La recompensa cubre el Yang y los materiales de un intento con un arma cuyo nivel mínimo de uso sea 20 o inferior. El intento puede destruir la pieza. Si el servidor muestra un pergamino con precio cero por la misión, el Taller evita el cobro inesperado y dirige al herrero.
- **Siguiente mejora**. Después de un éxito con el herrero normal, «Consultar siguiente» pide un nuevo presupuesto para la misma pieza. Requiere otra confirmación. El Taller muestra el saldo y elimina el aviso de pérdida al 100 %.

## Comprobaciones en Android

Se instaló el APK en el emulador x86_64 de 1 GB. El canal de ensayo usó una copia de la lista de NPC del mapa inicial con los tres herreros de la Torre en la posición local 672, 553. Cada personaje temporal de nivel 40 empezó con 100 000 Yang y una recompensa. La prueba cubre la interacción y el gasto de la recompensa. La entrada a la mazmorra, los pisos y la obtención natural de la recompensa siguen pendientes.

| Caso | Comprobación tras reconectar | Evidencia |
| --- | --- | --- |
| Armas · 20074 | Espada +1, 99 400 Yang y recompensa agotada | [Consulta](build/qa274/weapon/party-bench-quote.png) · [Registro](build/qa274/weapon.json) |
| Armaduras · 20075 | Pieza 11200 mejorada a 11201, 99 400 Yang y recompensa agotada | [Registro](build/qa274/armor.json) |
| Joyería · 20076 | Pieza 14000 mejorada a 14001, 99 400 Yang y recompensa agotada | [Registro](build/qa274/jewel.json) |
| Misión con espada +0 | Espada +1, pergamino intacto, segunda espada intacta y 100 000 Yang. La siguiente consulta costaba 1 200 Yang. | [Pergamino bloqueado](build/qa274/chain2/party-bench-blocked.png) · [Siguiente nivel](build/qa274/chain2/party-bench-next.png) · [Material ausente](build/qa274/chain2/party-bench-missing.png) · [Registro](build/qa274/chain2.json) |
| Misión con espada +6 | Intento al 50 % sin piel ni Yang. El arma se perdió, se gastó la oportunidad y quedaron 100 000 Yang. | [Consulta](build/qa274/waiver/party-bench-quote.png) · [Registro](build/qa274/waiver.json) |

En los tres casos de la Torre se verificó la cancelación antes de confirmar, la ausencia de una segunda oferta después de reconectar y el agotamiento de la recompensa en la base temporal. El servidor no manda una denegación explícita. La interfaz muestra «Sin confirmar» al agotar el tiempo de espera. La primera ejecución de la misión de espada +0 terminó en pérdida al 90 %. Se corrigió la prueba para distinguir el fallo aleatorio de un error técnico y se repitió con otro personaje.

## Estabilidad

Se completaron 96 ciclos de consulta y cancelación con el joyero en 909,4 segundos. Las 25 muestras de memoria PSS fueron de 207,1 a 216,0 MiB. El contador de dibujos del personaje avanzó de 266 a 53 763. La memoria pasó de 207,1 a 208,5 MiB entre la primera y la última lectura. Estos datos cubren esta sesión de Taller en el emulador.

## Repetición y límites

En el entorno aislado m2qa269 se usó `herramientas/workshop_live_smoke.py` con `--tower weapon`, `--tower armor`, `--tower jewel --seconds 900`, `--mission chain` y `--mission waiver`. Para el ensayo de la Torre se necesita el canal de pruebas con los tres NPC en las coordenadas indicadas. El catálogo de equipo incorpora ahora el nivel mínimo. Se regenera con `python herramientas/workshop_assets.py`.

[6 pruebas nativas](build/qa274/native.log) y [470 pruebas Python](build/qa274/regression.log) superadas. [Limpieza de datos temporales](build/qa274/cleanup.txt).

Faltan el recorrido de la Torre con recompensas obtenidas al jugar, la comparación con PC y sesiones de varias horas en teléfono ARM64 físico. Las áreas de inventario, misiones y rendimiento conservan su puntuación anterior.

SHA-256 824c233d946b6059d5d3375211744c45a4b979a114a80a9dcd4cd9f0da07a6a6
