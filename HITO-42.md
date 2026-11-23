# Hito 42 — combate por especie, Android 0.42.0 instalado y probado

La 0.42.0 (código 44) está instalada y probada en el Samsung. Compilan ARM64, x86_64 y el cliente PC. Los tres casos por especie, la regresión con un personaje normal y las tres recreaciones de actividad aprobaron. La entrega conserva el APK probado y las fuentes actuales, con hashes de verificación.

## Golpe final al 0 %

La primera prueba mostró que se bloqueaban los ataques cuando GC_TARGET anunciaba 0 %. El servidor calcula ese porcentaje con división entera: puede quedar vida por debajo de 1 %. Además, el estado STUN anterior a la muerte permite recibir un golpe final en PC; la muerte automática llega después si nadie lo remata.

El predicado compartido `IsAttackableMeleeTarget` exige un monstruo anunciado, objetivo confirmado y HP conocido, y bloquea a los muertos. Permite el 0 % y el STUN del enemigo. Se utiliza en el transporte de ataques, el inicio de la animación básica y la aproximación de Giro de espada. Conserva las comprobaciones de distancia, cadencia, arma, ventanas modales y estado del personaje propio. La vida, el daño y la muerte siguen dependiendo de los mensajes del servidor.

La prueba cifrada incluye 0 % con STUN, envío del ataque final y bloqueo después de una muerte confirmada. También cubre que el servidor quite primero la selección, anuncie la muerte por actualización, repita DEAD y reutilice después el VID para otro actor. El contador conserva un único enemigo recién atacado, con su generación y durante un máximo de cinco segundos; reconoce su muerte una vez. Ese contador no concede experiencia ni atribuye el crédito de una muerte.

## Trabajo preparado

Se añaden diagnósticos privados de la especie seleccionada y un máximo de dieciséis monstruos cercanos: eventos de ataque, golpes recibidos, movimiento y animación muestreada. No se guardan nombres de jugadores, identificadores de actores ni datos de cuentas en estas muestras. El diagnóstico utiliza el mismo muestreo compartido que el renderer.

`herramientas/species_combat_live_smoke.py` prepara una prueba independiente para jabalí, oso y tigre. Selecciona un modelo visible mediante una pulsación normal y exige confirmación del servidor. Abre el baúl de aprendiz y equipa la espada y armadura mediante el inventario normal. Espera una represalia antes de continuar atacando y exige daño real entrante y saliente, animaciones de ataque/reacción/muerte y muerte del objetivo comunicada por el servidor.

Cada caso utiliza dos personajes QA nuevos y la preparación en frío de nivel 5 del controlador de habilidades existente. El personaje de la prueba de enemigos recibe una reserva de vida de 60.000 puntos antes de su primera selección. El caso del tigre prepara también STR 120, comprobando primero el STR 6 de un guerrero recién creado. El servidor conserva las estadísticas y apariciones de sus monstruos; la espada y la armadura se obtienen del baúl mediante la interfaz normal. Esta prueba verifica protocolo y animaciones; no evalúa el balance de un personaje normal.

Se mantienen la validación de terreno, los marcadores de propiedad, las huellas de cuenta/personaje, la condición de no haber sido seleccionado, las escrituras condicionadas y la eliminación normal por protocolo, con retirada de índices y cachés. El primer intento de nivel 1 y los intentos previos a las dos correcciones quedaron guardados con su limpieza completa en `build/hito42-boar-primer-intento.json`, `build/hito42-boar-antes-remate.json` y `build/hito42-boar-antes-orden-muerte.json`.

El controlador espera a confirmar el cierre del inventario y puede seleccionar mediante el botón normal de cambio de objetivo en una zona concurrida. La prueba de combo permite hasta dos reintentos si el enemigo se movió durante la aproximación y todavía no se inició ningún golpe. Los intentos fallidos de preparación, selección y perfil del tigre, y el de aproximación de la regresión, también conservaron su informe y terminaron con limpieza completa. La verificación final incorpora estos informes.

El cliente PC conserva el bloqueo de la reacción durante un ataque; el muestreo compartido mantiene esa prioridad.

## Comprobaciones realizadas

- Compilación completa de PC, sin despliegue al cliente instalado.
- Compilación Android ARM64 y x86_64 y empaquetado del APK.
- 69 contratos CTest aprobados.
- 408 pruebas Python: 407 aprobadas y una omitida por la limitación de junctions en Windows.
- Contrato de combate cifrado ejecutado en ARM64, incluidos remate y orden de muerte.
- Otros 19 contratos ARM64 de recursos, controles y representación gráfica.
- Tres recreaciones de actividad con el mismo proceso y Python preparado en cada una.
- 116 bibliotecas ELF verificadas en el APK.
- Procedencia, integridad y formato de los 10 modelos y 38 clips originales comprobados.
- Los tres casos físicos por especie aprobaron ataque, reacción, muerte, remate al 0 % y limpieza. Se revisaron sus doce capturas.
- La regresión de nivel 1 aprobó recogida con recompensa y retirada visual, muerte natural, rechazo de una reaparición prematura, reaparición confirmada y persistencia tras reentrada. Se revisaron sus cuatro capturas adicionales.

Los registros de esta sesión están en `build/hito42/`, `build/logs/` y los informes `build/resultado-*.json`. El servidor existente se arrancó para las pruebas LAN; no se recompiló ni desplegó código de servidor. Antes del arranque se comprobó que los ejecutables de los canales coincidieran con los instalados.

## Reconstrucción y auditoría

Desde esta carpeta, con las dependencias locales ya instaladas:

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_recursos_mobs.py
```

Las compilaciones de PC y Android se hacen desde las mismas fuentes. El comando de PC compila y comprueba el adaptador de paquetes sin reemplazar el cliente instalado. No hay nuevas dependencias ni conversión de modelos en este hito.

## Pruebas con el teléfono conectado

Desde esta carpeta, con el Samsung propio desbloqueado:

```powershell
python -B herramientas/android_smoke.py --serial R5CY93RPZVD --install --exercise
python -B herramientas/species_combat_live_smoke.py --family boar --serial R5CY93RPZVD
python -B herramientas/species_combat_live_smoke.py --family bear --serial R5CY93RPZVD
python -B herramientas/species_combat_live_smoke.py --family tiger --serial R5CY93RPZVD
python -B herramientas/world_actions_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/combat_native_smoke.py
python -B herramientas/dynamic_shadow_native_smoke.py
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
python -B herramientas/verificar_hito42.py --capturas-revisadas
python -B herramientas/entregar_hito42.py
```

Cada caso conserva su informe en `build/hito42-<familia>.json`. Si hay una interrupción, el mismo comando con `--recover build/hito42-<familia>.json` retira exclusivamente sus cuentas propias y conserva el informe actualizado de recuperación. La recuperación no sustituye una prueba de combate aprobada: se debe repetir después el caso completo.

La regresión de objetos, muerte, reaparición y reentrada usa aparte personajes ordinarios de nivel 1. La revisión visual, los tres combates, la regresión, los contratos ARM64 y la recreación de actividad terminaron antes de congelar la entrega. Los personajes QA y sus cachés quedaron retirados, incluida la preparación de fuerza del caso del tigre. Las apariciones, estadísticas de los enemigos y recursos gráficos originales se conservan.
