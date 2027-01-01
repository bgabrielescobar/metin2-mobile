# Hito 22 — primeras habilidades del guerrero, Android 0.22.0

Android 0.22.0 está instalado y probado en el Samsung SM-S731B, Android 16/API 36. Se comprobaron aprendizaje táctil, las tres habilidades, animaciones originales con arma sincronizada, consumo de maná, cambios reales de estadísticas, recarga, reentrada y limpieza de los personajes temporales. PC y Android ARM64/x86_64 compilan sobre los componentes compartidos.

## Cambios

- Aura de espada y Berserk para la doctrina corporal; Cuerpo fuerte para la mental.
- Dos accesos táctiles a la izquierda del botón de ataque, según la doctrina. Usan los iconos y casillas originales de Metin2. Las habilidades sin aprender abren la ventana de entrenamiento.
- Botón «Habilidades» debajo del estado del mundo. Ventana con maná, puntos, nivel, estado, uso y entrenamiento. Marcos y botones proceden de ETC.pck.
- Aprendizaje con puntos mediante el comando normal `/skillup`. Solo se muestra el nuevo nivel y se descuentan los puntos cuando llegan los datos del servidor. Una petición queda pendiente hasta confirmación o tiempo de espera.
- Animaciones originales de guerrero masculino y femenino y movimiento del arma sincronizado. Se conservan los clips de caminar, correr, combo y muerte.
- El servidor confirma el efecto, maná y estadísticas. El envío de un paquete no se presenta como un buff conseguido. La cuenta regresiva de recarga es una estimación conservadora del cliente, basada en las reglas actuales del servidor.
- Guardas contra repeticiones, poco maná, doctrina equivocada, muerte, aturdimiento, montura, transformación y acciones incompatibles. Aura requiere una espada de una mano en esta fase. El movimiento se detiene al lanzar; se suelta y vuelve a usar la palanca para reanudarlo.
- Teclado: K abre la ventana; 1 y 2 usan las habilidades. L1/R1 permiten los mismos accesos con mando. Retroceder cierra la ventana; Tab/flechas y Enter permiten navegarla.

La doctrina debe elegirse mediante el flujo original del maestro en PC. La selección de doctrina y el entrenamiento con libros todavía no tienen flujo completo en Android. El botón de una habilidad maestra explica que los libros se usan desde PC.

## Reglas actuales

Las fórmulas se leyeron de `player.skill_proto` y `common.locale`, sin datos de cuentas. El cliente antiguo contiene tiempos distintos; se utiliza el snapshot público `dependencias/habilidades-guerrero/reglas-publicas.json`.

| Habilidad | Maná en nivel 1 | Recarga base en nivel 1, velocidad de hechizo 100 | Atributo primario recibido |
|---|---:|---:|---|
| Aura de espada | 110 | 30 s | Grado de ataque |
| Berserk | 57 | 63 s | Velocidad de ataque |
| Cuerpo fuerte | 91 | 63 s | Grado de defensa |

Para interpretar los efectos, `skill.cpp` traduce `ATT_GRADE` a `POINT_ATT_GRADE_BONUS` (95) y `DEF_GRADE` a `POINT_DEF_GRADE_BONUS` (96). Son distintos de los puntos derivados de ataque (18) y defensa (16). Berserk usa el punto de velocidad de ataque (17). La confirmación compara el tipo de habilidad y su punto primario; otro efecto no confirma la petición.

El coste y la recarga aumentan con la potencia de la habilidad. El servidor decide finalmente su aplicación y puede modificar estos valores con sus reglas. La recarga local incluye un margen de 250 ms. La animación dura 2 s para Aura y Cuerpo fuerte y 2,667 s para Berserk. No se cambió el balance del servidor.

## Validación completada

- 38 contratos compartidos de CTest: protocolo cifrado, entrenamiento, las tres habilidades, ambos tamaños históricos de `time_t`, orden de maná/efecto, recarga, recuperación, muerte, datos inválidos y limpieza de sesión.
- 122 comprobaciones Python, incluidas las restricciones de propiedad y creación de los personajes temporales de prueba.
- 28 apariencias de armadura del guerrero, con 11 clips por colección. Máximo de poses: 35.467.824 bytes, dentro del límite de 67.108.864 bytes. El máximo de clips pasa de 8 a 12 y conserva ese límite de memoria.
- 34 fuentes originales de las habilidades comparadas con los PCK de PC; seis clips de cuerpo/arma, manifiesto y reglas públicas comprobados dentro del APK.
- Regresión de combos: diez clips, 80 combinaciones de armadura/clip y error numérico máximo 0,0000457764.
- Cliente PC completo compilado y adaptador de paquetes comprobado. No se desplegó el ejecutable sobre el cliente instalado.
- Android ARM64 y x86_64 compilados. Auditoría de 116 bibliotecas ELF, dependencias, contenido del APK y alineación de 16 KiB.

También pasaron cuatro contratos nativos ejecutados en el Samsung. Los ejecutables temporales se retiraron y la app quedó con habilidades y controles vacíos después de salir. Se revisaron siete capturas finales.

| Prueba física, habilidad nivel 1 | Antes | Después |
|---|---:|---:|
| Aura: grado de ataque recibido | 22 | 28 |
| Berserk: velocidad de ataque recibida | 142 | 144 |
| Cuerpo fuerte: grado de defensa recibido | 50 | 60 |

Los tres casos recibieron el efecto del servidor y bloquearon la repetición. Se observaron cuerpo y arma en el mismo fotograma durante cada animación. El aprendizaje consumió un punto por habilidad y una conexión nueva conservó los niveles. Berserk y Cuerpo fuerte conservaron su efecto vigente.

Aura de espada termina al cerrar sesión: el servidor original retira el equipo durante `ClearItem`, y `SetWear(WEAR_WEAPON, NULL)` elimina ese efecto. Al volver a entrar se conserva su nivel aprendido y se vuelve a lanzar para activarla. Se mantiene esa regla; no se reaplica un buff ficticio desde el cliente.

`verificacion/hito-22.json` vincula la prueba al APK exacto, sus fuentes y capturas. `verificacion/hito-22-compilacion.json` conserva el registro anterior de preparación, previo a la prueba física y a la corrección de los puntos de efecto. La entrega final está en `entregas/hito-22/`. No se ha reiniciado ni desplegado el servidor.

## Archivos principales

- `compartido/include/m2/net/Skills.h`: alcance, costes, recarga y estado recibido.
- `compartido/src/SkillsClient.inc`: paquetes originales, aprendizaje, efectos y guardas.
- `plataformas/android/SkillUi.inc`: botones, ventana, animación y diagnósticos sin identidad.
- `compartido/src/TouchControls.cpp`: captura independiente de los dedos de habilidades.
- `herramientas/skill_assets.py` y `dependencias/habilidades-guerrero/`: conversión y recursos compartidos.
- `compartido/tests/skills_client_test.cpp` y `skill_models_test.cpp`: protocolo y animaciones.
- `herramientas/skills_live_smoke.py`: prueba física prevista; `skills_native_smoke.py`: contratos nativos del teléfono.

## Comandos para reconstruir y repetir la comprobación

Desde esta carpeta, con los compiladores y SDK ya instalados:

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_habilidades.py
python -B herramientas/verificar_recursos_combo.py
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_hito22.py --solo-compilacion
```

Con el Samsung conectado, autorizado y desbloqueado:

```powershell
python -B herramientas/android_smoke.py --install --exercise
python -B herramientas/skills_live_smoke.py
python -B herramientas/skills_native_smoke.py
```

La prueba LAN utiliza una sola reconexión completa para comprobar posición y efectos, y crea dos guerreros temporales propios, sin seleccionarlos antes de preparar el escenario. Un UPDATE condicionado a toda su identidad les asigna nivel 5, doctrina y cuatro puntos. No modifica atributos, Yang, blobs de habilidades, privilegios GM ni jugadores existentes. Las habilidades se aprenden pulsando los botones normales. Una conexión nueva confirma los niveles, Berserk/Cuerpo fuerte vigentes y la retirada original de Aura al salir. El borrado normal del personaje retira sus cachés antes de limpiar cuenta, índice y archivo temporal.

Si la prueba LAN se interrumpe, conservar el informe y recuperar con:

```powershell
python -B herramientas/skills_live_smoke.py --recover build/resultado-world-live-android.json
```

Tras completar la prueba y revisar sus siete capturas:

```powershell
python -B herramientas/verificar_hito22.py --capturas-revisadas
python -B herramientas/entregar_hito22.py
```

Siguen pendientes las habilidades ofensivas, otras clases y armas, efectos MSE/halos, selección móvil de doctrina, libros, ejes analógicos de mando y el resto del mundo. Los frontends PC/Android siguen separados sobre componentes compartidos. Compilar el cliente PC no implica que este use ya toda la interfaz nueva de Android.
