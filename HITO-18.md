# Hito 18 — Android 0.18.0: primer ataque real

Instalado y probado en Samsung SM-S731B, ARM64/API 36. Al seleccionar un
enemigo aparece **Atacar**, con el botón y el panel originales. Una pulsación
busca una ruta cercana y prepara un golpe. La espada sigue las mismas muestras
del cuerpo y CG_ATTACK se solicita en el instante AttackingStartTime del MSA
original. No hay repetición automática; pulsa otra vez para otro golpe.

Esta primera fase admite guerreros masculino y femenino con espada de una mano.
Usa el primer golpe original de `onehand_sword/combo_01` y añade el clip `dead`.
Son cuatro clips de esqueleto y cuatro trayectorias de mano, **619.520 bytes**
sin comprimir, compatibles con 32 combinaciones de malla/clip de armadura. Se
compararon 357.735 vértices de poses con el SDK original; el mayor error medido
fue 0,0000457764. Doce fuentes coinciden con PC.pck/pc2.pck y los nueve archivos
del catálogo coinciden exactamente con el APK.

El personaje muestra su vida actual/máxima recibida. Alcance, cadencia y ventanas
pendientes conservan las guardas del núcleo. Abrir el inventario, seleccionar
otro objetivo o desconectar cancela el golpe/acercamiento. El reloj compartido
permite un solo instante de impacto y evita golpes atrasados después de una
pausa larga. Teclado: Espacio/Enter; mando: A sobre el enemigo seleccionado.
Los gestos de cámara siguen separados de los botones. La muerte propia detiene
el movimiento y congela el último cuadro del clip; resurrección y su interfaz
siguen pendientes y no recibieron prueba física en esta fase.

La prueba física abrió el cofre normal de un personaje temporal de nivel 1,
equipó espada +5 y armadura +5, seleccionó un **Lobo Hambriento de nivel 3** y
pulsó Atacar una vez. El servidor recibió un ataque y devolvió daño al objetivo;
GC_TARGET pasó de **100 % a 36 %**. Se dibujaron 85 cuadros de ataque y se
comprobó la sincronización cuerpo/arma. También llegó daño al protagonista.
Una nueva entrada conservó ambas piezas equipadas, con contadores/acción de
combate vacíos. No se probó matar al enemigo: permaneció vivo al 36 %.

Pasaron **32 contratos CTest**, 92 comprobaciones Python del ámbito afectado,
la comparación de clips/armaduras y la auditoría de 116 ELF/16 KiB. PC completo
y Android ARM64/x86_64 compilan. El contrato cifrado de tres escenarios también
pasó como ejecutable ARM64 en el teléfono. La prueba de arranque, botones,
teclado, Atrás y reanudación pasó en el mismo APK de **320.891.427 bytes**.
Se revisaron cuatro capturas de combate. Selección/recorrido/tienda del NPC
pasaron como regresión y las dos cuentas/personajes/objetos/índices/cachés
temporales y la marca QA quedaron retirados mediante el protocolo normal.

Dos intentos previos se detuvieron por una llamada recursiva del verificador;
ambas limpiezas fueron completas. Se corrigió el despacho y se añadió su prueba
de regresión antes del intento final. El informe de errores conserva solo tipo
y ubicaciones acotadas, sin texto de excepción, credenciales ni variables.

Desde `metin2-local`, con los compiladores y dependencias de las fases previas:

```powershell
python -B proyecto-multiplataforma/herramientas/battle_assets.py
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py pc
python -B proyecto-multiplataforma/herramientas/build.py android --apk
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/verificar_recursos_combate.py
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/battle_live_smoke.py
python -B proyecto-multiplataforma/herramientas/combat_native_smoke.py
python -B proyecto-multiplataforma/herramientas/verificar_hito18.py --capturas-revisadas
```

La entrega incluye los clips ya convertidos para construir sin regenerarlos.
Los tests numéricos contra el SDK necesitan los fuentes originales y los
conversores offline de las fases 15 y 17. No se modificó ni reinició el servidor
o el cliente PC instalado. El núcleo es compartido; los frontends continúan
separados. Solo guerrero masculino/espada y equipo inicial se observaron en el
teléfono; guerrera y las demás armaduras pasan la reconstrucción nativa.

Siguen pendientes combos completos, otras clases/armas, habilidades, disparos,
PvP, metines tipo 2, animaciones de combate remoto, números/efectos de daño,
resurrección y recogida de recompensas. El terreno mejorado de 0.17.1 se conserva.
Consulta `verificacion/hito-18.json` y `entregas/hito-18/LEEME.md`.
