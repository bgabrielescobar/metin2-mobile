# Hito 41 — Más habitantes originales, Android 0.41.0

Se incorporan al catálogo portable el herrero, el alquimista, el jabalí, el oso y el tigre. Se usan los modelos, materiales y animaciones originales del juego. Sus aliases siguen la primera declaración de `npclist.txt`, como el cliente PC.

El catálogo pasa de 5 a 10 modelos, de 17 a 38 clips y alcanza 69 aliases. Incluye 66 nombres españoles procedentes de las tablas del servidor. Los 17 archivos de geometría y animación anteriores conservan sus bytes. Los nuevos datos se guardan en `dependencias/actores-combate`, que ahora tiene prioridad sobre las cachés de compilación.

## Movimientos originales opcionales

El oso solo declara un ataque principal; el tigre no declara WALK. El nuevo formato `m2actors-v3` permite omitir esas variantes y sigue exigiendo reposo, carrera, ataque, reacción y muerte a los monstruos.

La reproducción compartida usa el ataque principal si no existe una segunda variante. Ante un movimiento sin WALK utiliza el RUN original; si falta RUN pero existe WALK, usa WALK. Si no existe ningún movimiento, conserva el reposo. Las posiciones y duraciones del desplazamiento siguen viniendo de la red. No se generan clips, daño, spawns ni estadísticas nuevos.

El renderer normal y el paso de sombras usan el mismo muestreo. Los NPC nuevos incorporan su reposo original; no se amplía en esta fase su repertorio de movimiento. El límite global de actores permanece en 64 MiB de GPU y el catálogo de archivos ocupa aproximadamente 16,1 MiB.

## Comandos

La revisión visual también detectó un defecto heredado del tinte de las sombras. `CTerrainImpl::GetShadowMapColor` lee palabras RGB555 y el material de PC las convierte con `D3DXCOLOR(DWORD)`, en orden ARGB. El port estaba leyendo el rojo como RGB565 y normalizando los bytes en orden inverso, lo que daba tonos verdosos a personajes y animales.

La corrección conserva la fórmula original `(g,g,r)` del terreno y usa después el orden RGB real del material. Los sesenta archivos RAW conservan exactamente sus bytes. Un contrato nuevo compila directamente el fragmento del código nativo y compara las 65.536 palabras posibles con el constructor D3DXCOLOR: 196.608 componentes, con error máximo observado de 5,96046e-08. Las pruebas de Android incluyen las sesenta celdas originales.

La prueba de tigres anterior a esta corrección terminó con una muerte natural. Su salida falló porque intentó usar el botón del mundo, bloqueado por el diálogo de muerte; la automatización ahora usa el botón «Volver» de ese diálogo. Las dos cuentas quedaron retiradas también en ese intento. Los informes anteriores al ajuste de color se conservan con sufijo `-antes-color.json` y no acreditan la APK final.

Desde esta carpeta:

```powershell
python -B herramientas/actor_converter10/export_actors.py --combat --expanded --output build/hito41/actores
python -B herramientas/build.py core
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_recursos_mobs.py
```

La exportación se valida con `actor_models.actor_files` antes de copiar sus entradas a `dependencias/actores-combate`. `python -B herramientas/target_labels.py` actualiza los nombres una vez promovido el catálogo. Para reconstruir el APK con las fuentes entregadas se utilizan los datos ya convertidos; no hace falta ejecutar el SDK de conversión.

En el Samsung propio conectado y con los servicios LAN activos:

```powershell
python -B herramientas/android_smoke.py --serial R5CY93RPZVD --install --exercise
python -B herramientas/expanded_actors_live_smoke.py --family boar --serial R5CY93RPZVD
python -B herramientas/expanded_actors_live_smoke.py --family bear --serial R5CY93RPZVD
python -B herramientas/expanded_actors_live_smoke.py --family tiger --serial R5CY93RPZVD
python -B herramientas/world_actions_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/dynamic_shadow_native_smoke.py
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
python -B herramientas/verificar_hito41.py --capturas-revisadas
python -B herramientas/entregar_hito41.py
```

Cada observación de especies usa dos cuentas QA nuevas, con colocación en frío antes de su primera selección, terreno comprobado y eliminación normal por protocolo. Las ubicaciones proceden de las apariciones existentes y se seleccionaron por concentración de grupos; no se cambian los regens. Los informes se guardan como `build/hito41-boar.json`, `hito41-bear.json` y `hito41-tiger.json`. La recuperación usa el mismo comando/familia y `--recover build/hito41-boar.json`, según el informe correspondiente.

La primera prueba de jabalí en una zona de baja concentración agotó el tiempo de observación y retiró correctamente sus dos cuentas QA; se conserva como `build/hito41-boar-primer-fallo.json` y no se cuenta como prueba aprobada.

## Alcance

Los modelos nuevos se usan en cualquier mapa compatible donde el servidor anuncie esos aliases. La observación física de esta fase corresponde a ubicaciones de Shinsoo en ARM64; x86_64 se compila y audita. La presencia y animación observadas no acreditan por sí solas cada transición de ataque, reacción y muerte de cada especie nueva. Esos clips proceden del SDK y los casos de variantes ausentes tienen contratos compartidos.

Siguen pendientes otras familias, las apariencias alternativas de animales, más clases y habilidades con validación física, monturas y otros sistemas del juego. La base PC se compila sin desplegarla y el servidor conserva su balance y sus datos.

La observación de familias nuevas comprueba presencia y animación; registra movimiento solo si se recibe de forma natural. Después de las muestras mínimas espera hasta dos segundos adicionales por ese movimiento. La regresión de combate mantiene su observación y sus requisitos completos.

Una desconexión USB dejó pendiente una cuenta QA. La recuperación normal terminó con PASS; un defecto del envoltorio copió después el informe global antiguo encima del recuperado. El envoltorio quedó corregido y tiene una prueba específica. Una auditoría posterior, solo de lectura, confirmó cero filas de las dos cuentas en las tablas relacionadas y ausencia de la puerta QA. Esa auditoría queda incorporada en la verificación final.


## Resultado observado

APK 0.41.0 (versionCode 43) instalada y probada en Samsung SM-S731B, SHA-256 5588a5eaa54f078775a34ce9ff4b913d8a29fe0b942d6e0be3981f1f8fac8352. Compilan PC completo y Android ARM64/x86_64. Pasaron 69 contratos CTest, 403 pruebas Python con una prueba adicional omitida por el entorno (404 en total), 19 contratos nativos en ARM64 y tres recreaciones de actividad. Se auditaron 116 ELF y 120 recursos de origen del catálogo.

Las tres observaciones finales confirmaron los cinco modelos nuevos, sus animaciones y la retirada de sus seis cuentas temporales. Se revisaron las seis capturas finales con los colores corregidos. Los actores ocuparon 28.581.580 bytes de GPU (aproximadamente 27,3 MiB), dentro del límite de 64 MiB.

La regresión de combate y objetos confirmó recogida y retirada visual de un drop, muerte, resurrección y persistencia al reingresar; sus dos cuentas también quedaron retiradas. La versión anterior permanece congelada en entregas/hito-40/.

