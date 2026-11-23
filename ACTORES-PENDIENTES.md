# Incorporación de actores: auditoría de fuentes

31 de octubre de 2026. Lectura de los fuentes y recursos locales; no se ejecutaron builds, DB, ADB, cuentas ni decompilación. Este informe no acredita renderizado de NPC o enemigos en Android.

El siguiente informe conserva una auditoría previa a la compilación final del hito 09. El hallazgo de búsquedas QA fuera de las pruebas fue corregido: ambos controles requieren `TestInputEnabled()` y tienen un intento por posición estable. La compilación final pasó el cruce físico y la confirmación por MAIN nuevo. La carga síncrona de vecinos continúa siendo una limitación de rendimiento pendiente.

## Revisión independiente del terreno Hito09, antes de la corrección QA

`TerrainView.cpp` y la integración de `TerrainScene` en `GameResources.cpp` usan ejes coherentes: la escena y el actor conservan coordenadas positivas relativas al mapa, y los vértices de cada celda suman `(cellX*25600,-cellY*25600)` una sola vez al subirlos a GPU. Todas las celdas comparten cámara; se limpia profundidad una vez por frame y se restaura el estado GL. La sincronización conserva celdas existentes, prepara las nuevas antes de retirar las viejas y elimina las pendientes si falla un upload. No encontré un bloqueo concreto del cruce de celda en esta revisión estática.

Hallazgo de rendimiento: `DrawWorld` llama siempre a `FindWalkTest` y `FindSeamTest`, también fuera de QA. `FindWalkTest` puede repetir ocho búsquedas A* por frame si no encuentra un destino válido. `FindSeamTest`, aunque tiene latch, puede intentar 56 búsquedas y raycasts al acercarse a un borde. La ventana alcanza 589.824 nodos y cada A* reserva varios arrays. En una zona bloqueada esto puede producir tirones del hilo de dibujo. Conviene habilitar estos rectángulos de prueba únicamente con la marca QA existente; al menos, poner latch y reintentos acotados en ambos. La carga/decodificación y subida de vecinos también son síncronas al cruzar, por lo que todavía no se puede prometer ausencia de tirones en todos los teléfonos.

Si la transacción GPU falla, el renderer conserva la ventana anterior. El controlador bloquea nuevos recorridos y no pisa una corrección del servidor con coordenadas antiguas. CPU y GPU pueden quedar con revisiones distintas tras ese fallo; sería útil publicar ambas revisiones en diagnóstico. No es un falso éxito: el contador de cambios solo avanza después de `Sync` correcto.

## Contrato de red actual

Fuentes canónicas: `server-src/src/game/packet_structs.h`, `server-src/src/common/packet_headers.h`, `server-src/src/game/char.cpp:866` y `client-src/src/UserInterface/Packet.h:1285`. Los paquetes están empaquetados a un byte y todos empiezan por `uint16 header,length`, little endian. `CHARACTER_NAME_MAX_LEN` es **64**, de modo que los campos nombre ocupan 65 bytes. No deben reinterpretarse con estructuras dependientes de ABI.

| Mensaje | Header / bytes | Campos por offset desde el inicio |
|---|---|---|
| CHARACTER_ADD | `0x0205` / 38 | VID u32@4, ángulo float@8, x/y/z i32@12/16/20, tipo u8@24, raza u16@25, movimiento/ataque u8@27/28, estado u8@29, affects u32@30/34 |
| CHAR_ADDITIONAL_INFO | `0x0207` / 97 | VID@4, nombre65@8, partes u16[4]@73 (armadura/arma/cabeza/cabello), imperio@81, guild u32@82, nivel u32@86, alineación i16@90, PK@92, montura u32@93 |
| CHARACTER_UPDATE / UPDATE2 | `0x0209/020a` / 38 | VID@4, partes u16[4]@8, movimiento@16, ataque@17, estado@18, affects u32@19/23, guild@27, alineación i16@31, PK@33, montura u32@34 |
| CHARACTER_DEL | `0x0208` / 8 | VID u32@4; retirar solamente ese actor |
| MOVE | `0x0302` / 27 | función/argumento/rotación u8@4/5/6, VID@7, x/y i32@11/15, tiempo u32@19, duración u32@23; grados=rotación*5 |
| MAIN_CHARACTER | `0x0210` / 118 | VID@4, raza u16@8, nombre65@10, música25@75, volumen float@100, x/y/z i32@104/108/112, imperio@116, grupo habilidades@117 |
| WALK_MODE | `0x0219` / 9 | VID@4, modo u8@8 |
| STUN / DEAD | `0x0216/0217` / 8 | VID@4 |
| CHANGE_SPEED | `0x0218` / 10 | VID@4, velocidad u16@8 |

`CHARACTER_ADD2` (`0x0206`, 123 bytes) existe en el cliente PC pero su receptor indica que está en desuso; el servidor actual usa ADD seguido de ADDITIONAL. Su layout es VID@4, nombre65@8, ángulo@73, x/y/z@77/81/85, tipo@89, raza@90, partes@92, velocidades@100/101, estado@102, affects@103/107, imperio@111, guild@112, alineación@116, PK@118 y montura@119.

Los tipos son: enemigo=0, NPC=1, piedra=2, warp=3, puerta=4, edificio=5, PC=6, polymorph=7, caballo=8, goto=9. No confundir tipo con raza/modelo: las mascotas 36001–36005 son NPC con forma animal. `ConfigureWarBot` usa tipo PC y raza 0–3; sus partes y nombre llegan por ADDITIONAL como los jugadores.

`CHARACTER::EncodeInsertPacket` envía ADD para todos. Envía inmediatamente ADDITIONAL para PC, WarBot y NPC. Los enemigos comunes no necesitan esperar información adicional. Si el actor ya se desplaza, después envía MOVE hacia el destino pendiente con la duración restante y WALK_MODE. En el PC, `SNetworkActorData` interpola posición desde la posición actual hasta el destino durante `dwDuration`; FUNC_WAIT debe detener el movimiento. El servidor no devuelve al emisor sus MOVE normales: mantener separada la predicción del protagonista.

Mensajes posteriores para sincronización/combatientes: `GC::SYNC_POSITION` es **0x0304**, con cabecera4 y elementos VID/x/y de12 bytes; `GC::OWNERSHIP` es **0x0a41**, 12 bytes con ownerVID@4 y victimVID@8. No son el mismo mensaje ni sustituyen MAIN.

## Qué conserva Android hoy

`GameClient.cpp:243` valida fase/cifrado y consume frames conocidos. MAIN guarda el protagonista y POINTS sus atributos. ADD/ADD2 solo incrementan `entitiesSeen`; ADD actualiza posición únicamente si VID es el protagonista. MOVE ajeno se consume sin conservar nada. ADDITIONAL, UPDATE, DEL, DEAD, STUN, CHANGE_SPEED y WALK_MODE ajeno se descartan como paquetes ignorados. Por ello no existe todavía una colección persistente de otros actores que pueda dibujar el renderer.

Primer cambio de código recomendado: añadir `GameActor` y una tabla acotada por VID al núcleo compartido, con ADD/ADDITIONAL/UPDATE/DEL/MOVE/WALK_MODE/DEAD. Unir ADD y ADDITIONAL por VID (no usar un único pendiente global como el PC antiguo), no esperar ADDITIONAL para enemigos, reemplazar ADD repetido del mismo VID y limpiar la tabla al terminar sesión. Validar ángulos finitos, longitudes exactas, nombres acotados y número de actores. Conservar posiciones globales en red; convertir a MAP-local solo al presentar. Unknown VID en UPDATE/MOVE no debe fabricar personajes. Mantener MAIN y su predicción separados. La primera prueba no requiere enviar ataques ni comandos adicionales al servidor.

## Modelos mínimos reales para la siguiente fase

La resolución del cliente se encuentra en `playersettingmodule.py:1206` y `GameLib/RaceManager.cpp:103`: `root.pck/npclist.txt` relaciona vnum con nombre de raza y aliases; luego se leen MSM y `motlist.txt`. Las rutas prefijadas por `#` son locales a otro paquete y usan `shape.msm`, por ejemplo `#season1/npc/chagirap/`.

| Actor original | Resolución concreta | Animación mínima |
|---|---|---|
| Vendedora, vnum9003 | `NPC.pck`, `d:/ymir work/npc/goods/goods.msm` → `goods.gr2`, `goods.dds` | `motlist.txt`: WAIT→`wait.msa`→`wait.gr2` (MSA3,333333s). No tiene WALK/RUN declarado: mantenerla quieta, no inventarlos |
| Vendedor armas, vnum9001 y premium36053–36059 | `NPC.pck`, `d:/ymir work/npc/arms/arms.msm` → cuerpo y texturas originales | WAIT→`wait.msa`→`wait.gr2` (MSA4,666667s) |
| Lobo, vnum102 y103 | `Monster.pck`, `d:/ymir work/monster/wolf/wolf.msm`→`wolf.gr2` y texturas del modelo | WAIT→`00.msa/00.gr2`; WALK→`02.msa/02.gr2`; RUN→`03.msa/03.gr2`. MSA WALK0,866667s acumulaciónY=-75,81; RUN0,6s Y=-255,45 |
| Entrenador/progresión/guerra36050–36052 | `season1.pck`, `season1/npc/chagirap/{shape.msm,motlist.txt}` | Seguir los MSA originales; necesitan soporte de rutas season1, no sustituir por un comerciante distinto |

Los archivos sueltos existen bajo `client/assets/NPC`, `client/assets/Monster` y `client/assets/season1`. Tamaños actuales: NPC.pck18.612.255B; Monster.pck61.996.351B; season1.pck46.293.042B. Son menores que el límite por paquete de64MiB actual. El APK Hito09 todavía no incluye esos paquetes; debe elegirse un conjunto pequeño o añadirlos explícitamente y verificar sus hashes. `root.pck` y `locale.pck` ya incluyen npclist y `locale/es/mob_proto`.

El conversor C++ `model_export.cpp` **ya permite** `output body.gr2 motion.gr2` sin cabello; su canonicalización permite rutas seguras bajo `ymir work/` de NPC/Monster. El wrapper `export_models.py`, manifiesto/empaquetador de modelos y lector de texturas de `GameResources::PrepareCharacter` están especializados a ocho PC y a PC.pck/pc2.pck: hay que extenderlos con un manifiesto de actores separado y una lista permitida explícita de paquetes/prefijos. No aflojar la comprobación de rutas ni reemplazar el manifiesto de las ocho clases.

El `mob_proto` español es el contenedor MMPT comprimido mediante CLZO; `PythonNonPlayer.cpp:8` lo carga para nombres y datos. No hace falta ese lector completo para mostrar el primer modelo mediante el vnum recibido. Para los rótulos de enemigos debe portarse su lectura o exportarse una tabla local de datos desde los recursos propios con manifiesto de procedencia; no inventar nombres. El NPC suele enviar su nombre en ADDITIONAL, aunque el PC prefiere el nombre localizado de mob_proto si lo conoce.

## Secuencia verificable propuesta

1. Tabla de actores y pruebas de paquetes fragmentados/reorden ADD+ADDITIONAL, delete/readd, posiciones interpoladas y limpieza de sesión; no tocar movimiento del protagonista.
2. Exportar la vendedora9003 WAIT y lobo102 WAIT/WALK/RUN con el SDK existente; validar fuentes/texturas/topología y hashes. No añadir ataques hasta tener clips y reglas correctos.
3. Cache de mallas/poses/texturas por raza compartida entre instancias y transformaciones por VID. El `CharacterView` actual posee un set GPU completo por instancia: repetirlo para decenas de lobos multiplicaría memoria. Imponer presupuesto global y distancia visible antes de ampliar catálogo.
4. Mostrar solo actores realmente anunciados por el servidor; posición sobre alturas de `TerrainScene`, rotación original, reproducción por modo recibido e interpolación de MOVE. Desconocidos omitidos y contados en diagnóstico, sin usar el guerrero como sustituto.
5. Prueba QA con personaje temporal y ubicación segura existente: comprobar al menos un NPC y un enemigo visibles, desaparición al salir del rango, ausencia de fantasmas al regresar y limpieza normal del personaje. No modificar regens ni publicar cuentas en diagnósticos.

Límite de esta propuesta: presencia, apariencia base y movimiento de actores. Conversación/tiendas, combate, attachments de equipo, colisiones dinámicas y habilidades siguen siendo integraciones posteriores.
