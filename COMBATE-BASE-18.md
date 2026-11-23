# Continuación 18, fase A — protocolo de combate compartido

Después del mini parche de terreno 0.17.1 se implementó la primera fase del
combate en `compartido/`, compilada para Windows, ARM64 y x86_64. El teléfono
conserva el **APK de terreno 0.17.1**. Esta fase añade código y contratos; todavía
no ofrece un botón de ataque ni combate jugable desde la aplicación Android.

`GameClient::SendMeleeAttack(vid)` solicita un golpe básico mediante el paquete
original CG_ATTACK 0x0401 de 11 bytes, tipo cero. Requiere un enemigo tipo 0,
seleccionado y confirmado por GC_TARGET con vida mayor que cero, a un máximo
local de 250 unidades. El llamador debe elegir el arma/movimiento cuerpo a
cuerpo compatible y verificar la visibilidad. NPC, jugadores, cadáveres,
identidades desconocidas y objetivos sin confirmación quedan fuera de esta
primera fase. No se implementan todavía piedras tipo 2, PvP ni disparos.

La distancia utiliza la última posición solicitada, o el MAIN recibido si no
hay una solicitud; no declara esa posición confirmada. Se bloquean nuevos
golpes al caminar, sin vida, durante STUN/DEAD, diálogos/tiendas pendientes y
operaciones pendientes del inventario. La cadencia conservadora es de 500 a
2000 ms según POINT_ATT_SPEED limitado a 50–200. Cada golpe requiere una
llamada explícita; no hay repetición automática ni habilidades.

Se distinguen ataques encolados, escritos al socket y eventos de daño recibidos.
GC_DAMAGE_INFO 0x0410 exige exactamente 13 bytes; conserva banderas y daño
entero con signo. Solo admite eventos para el protagonista o actores conocidos.
Se conserva el último evento para diagnóstico, sin sumar ni restar vida ni
atribuirle la confirmación de un golpe concreto. GC_TARGET y POINT_CHANGE
siguen siendo las fuentes de vida. Una interfaz futura necesitará una cola
acotada de eventos si debe presentar todos los números de daño de un Poll.

STUN y DEAD propios impiden nuevas acciones; DEAD borra la selección. Un ADD
propio recibido reinicia esos indicadores. Cancelar, desconectar, fallar o
seleccionar personaje borra identidades, contadores y cuadros pendientes del
combate. No hay todavía interfaz de resurrección. Los dos bytes CRC históricos
de CG_ATTACK se conservan a cero: el servidor local los ensambla y descarta sin
verificarlos, y el cálculo original depende del ejecutable Windows.

La referencia es el código local de `Packet.h`,
`PythonNetworkStreamPhaseGame.cpp`, `server-src/src/common/packet_headers.h`,
`input_main.cpp`, `char_battle.cpp` y `desc.cpp`. No se modificó el servidor.

Pasaron **31 contratos CTest**, incluido `m2_combat_client_test`, con tres
escenarios cifrados: intercambio completo, longitud de daño inválida y flujo
truncado. Comprueban bytes exactos, posición solicitada frente a MAIN, alcance,
cadencia, separación entre envío/daño/vida, daño propio y desconocido,
STUN/DEAD, diálogos, tiendas, inventario y limpieza al cancelar. La compilación
completa del cliente PC y ambas bibliotecas Android pasó. El mismo contrato
ARM64 se ejecutó en el **Samsung SM-S731B/API 36** mediante loopback y datos
ficticios en memoria; sus tres escenarios pasaron y el ejecutable temporal fue
retirado. Esa prueba no contacta el servidor LAN ni modifica la app.

Desde `metin2-local`:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py pc
python -B proyecto-multiplataforma/herramientas/build.py android
python -B proyecto-multiplataforma/herramientas/combat_native_smoke.py
python -B proyecto-multiplataforma/herramientas/verificar_combate_base.py
```

La última compilación Android de esta fase se hizo directamente con CMake para
`m2portable` y `m2_combat_client_test` en ambos árboles existentes. No se
empaquetó otro APK; el resultado histórico `resultado-android.json` sigue
describiendo el APK visual 0.17.1, cuyos bytes se preservan en su propia entrega.

El siguiente paso es añadir al frontend Android el control de ataque usando
recursos originales, animaciones y tiempos de impacto/combos, efectos y muerte;
después se deberá probar un enfrentamiento real con el servidor. Aún no se
acredita daño contra enemigos reales desde la aplicación móvil.

Consulta `verificacion/combate-base-18.json` y la entrega `continuacion-18-base`.
La base comparte componentes; el frontend original de PC y el de Android
continúan separados.
