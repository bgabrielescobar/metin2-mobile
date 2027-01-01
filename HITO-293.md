# Hito 293 · Combos y ocho doctrinas en Samsung

[APK 1.0.249](build/qa294/1.0.249.apk) · [Avance estimado](AVANCE-PORT.md) **84 %** · [Mediciones](build/qa293/summary.json)

Se probó la aplicación instalada en el Samsung SM-S731B mediante gestos automatizados sobre los controles de Android. Se usaron cuentas temporales, servidor LAN aislado y el mismo APK del hito 292. Los cambios se hicieron en la automatización y la comprobación de resultados.

## Combos

El guerrero completó las cuatro fases tanto con [cuatro toques](build/qa293/taps/resultado-world-live-android.json) como con [una pulsación mantenida](build/qa293/hold2/resultado-world-live-android.json). En los dos casos hubo cuatro contactos al mismo jabalí, tres paquetes de daño al objetivo y una muerte. No se contabiliza un cuarto paquete. El arma y el cuerpo se sincronizaron en las cuatro fases. Al reconectar se conservó el equipo sin arrastrar ataques pendientes.

El primer intento manteniendo el botón terminó con un control no disponible después del combate. El validador ahora reintenta únicamente controles de navegación y cierre que no llegaron a recibir el toque. Si el objetivo desaparece, comprueba la deselección sin pulsar encima del mundo. El intento fallido no se contabiliza.

Se contrastaron las dos variantes de guerrero con espada a una y dos manos. El [lector de la tabla compilada](herramientas/combat_timing_dump.cpp) y el [comparador](herramientas/combat_parity.py) verifican 16 movimientos, cinco valores por movimiento. Para la duración se usa la pista exportada de GR2, como en ActorInstanceMotion.cpp. El tercer MSA de la guerrera indica 1,066667 segundos y la pista dura 1,166667. Para las ventanas de entrada y el impacto se usan los MSA, incluido el evento de daño del cuarto ataque. La mayor diferencia con Android es inferior a un microsegundo. Solo se probó en vivo al guerrero con espada a una mano en este recorrido.

## Combate, botín y resurrección

El primer recorrido de botín se detuvo cuando el enemigo murió tras tres contactos. Se separó el criterio que permite continuar la prueba de recogida del que acredita un combo completo. No se sumó aquel intento a los combos. El [segundo recorrido](build/qa293/cycle2/resultado-world-live-android.json) pasó con enemigos normales y el protocolo de recogida ITEM_PICKUP 0x0505 de PC. El [panel](build/qa293/cycle2/npc-ciclo-panel.png) bloqueó el desplazamiento mientras estuvo abierto. Una petición y una recompensa de 7 Yang hicieron que los objetos visibles bajasen de ocho a siete.

El guerrero [murió con 0 de vida](build/qa293/cycle2/npc-ciclo-muerte.png). El intento temprano de /restart_here mantuvo el estado de muerte. Tras la espera, el segundo intento lo [revivió con 50 de vida](build/qa293/cycle2/npc-ciclo-revivido.png). Se consumió una poción y se volvió a equipar la armadura. El [reingreso](build/qa293/cycle2/npc-ciclo-reentrada.png) confirmó los 7 Yang y el contenido final de la mochila. El cliente PC usa el mismo comando en uirestart.py. No se probó /restart_town.

## Habilidades

Cada personaje comenzó en nivel 5, aprendió una habilidad y la usó contra un enemigo. Se verificaron el gasto de un punto de habilidad, el consumo de maná, la sincronización, el daño positivo y el fin del ataque. Las posiciones de las técnicas y los mensajes de ataque y lanzamiento se cotejaron con las fuentes de PC, sin ejecutar su cliente gráfico.

| Técnica | ID | Disparos | Golpes directos | Dibujos sincronizados | Eventos con daño |
| --- | ---: | ---: | ---: | ---: | ---: |
| [Giro de espada](build/qa293/giro/party-shot-hit.png) | 2 | 0 | 8 | 241 | 8 |
| [Golpe de espada](build/qa293/golpe/party-shot-hit.png) | 20 | 1 | 0 | 168 | 1 |
| [Nube tóxica](build/qa293/nube/party-shot-hit.png) | 35 | 1 | 0 | 182 | 1 |
| [Flecha de fuego](build/qa293/flecha/party-shot-hit.png) | 48 | 1 | 0 | 242 | 1 |
| [Anular magia](build/qa293/disipar/party-shot-hit.png) | 66 | 1 | 0 | 241 | 1 |
| [Golpe oscuro](build/qa293/oscuro/party-shot-hit.png) | 76 | 1 | 0 | 178 | 1 |
| [Talismán volador](build/qa293/talisman/party-shot-hit.png) | 91 | 1 | 0 | 182 | 1 |
| [Talismán volador, repetición](build/qa293/talisman2/party-shot-hit.png) | 91 | 1 | 0 | 182 | 1 |
| [Garra del relámpago](build/qa293/relampago/party-shot-hit.png) | 108 | 1 | 0 | 181 | 1 |

Los eventos no son puntos de vida. Las dos pruebas correctas de Talismán volador no descartan el fallo intermitente observado en el hito 281. Se acreditan los recorridos principales de las ocho doctrinas, no todas las habilidades ni todas las variantes de equipo.

[Pruebas Python](build/qa293/regression.log) · [Pruebas nativas](build/qa293/ctest.log) · [Limpieza](build/qa293/cleanup.txt)
