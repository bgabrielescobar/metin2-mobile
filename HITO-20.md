# Hito 20 — Android 0.20.0: recogida y resurrección

El botón **Recoger** abre una lista de objetos del suelo a menos de 20 metros,
ordenados por cercanía y paginados de cinco en cinco. Al elegir uno, el personaje
se acerca por un camino transitable y solicita recogerlo al entrar en alcance.
Los objetos reservados para otros jugadores se muestran como reservados.
Cerrar, cambiar de acción, perder el objeto o quedar sin vida cancela el
acercamiento. La petición ya enviada espera la respuesta del servidor.

Las ventanas usan el tablero fino, las esquinas, el cierre y los botones de los
paquetes originales. Escalan con el lienzo existente y respetan su zona segura.
Tocar el mapa detrás de una ventana no mueve al personaje. **Z** abre la lista;
Atrás la cierra. Tab/flechas recorren sus controles y Enter/A los activan.

Al morir aparece **Revivir aquí**, junto a **Volver**. Se conserva la conexión
en PHASE_DEAD; antes esta fase provocaba un rechazo del protocolo. El servidor
decide cuándo permite reiniciar. Una petición pendiente no modifica la vida ni
levanta al personaje. La confirmación exige CloseRestartWindow, una nueva
posición propia recibida, estado vivo y HP positivos. Una petición sin respuesta
agota su espera y permite reintentar. No se añade un contador local que pueda
discrepar con las reglas del servidor.

El núcleo común implementa los paquetes originales CG_ITEM_PICKUP y
GC_ITEM_GROUND_ADD/DEL/OWNERSHIP. La tabla está limitada a 2048 objetos, comprueba
las longitudes y respeta las reservas recibidas. Solo permite una recogida
pendiente, con guardas de distancia, cadencia, vida, inventario e interacción.
No considera la desaparición del suelo como prueba suficiente: requiere además
un aumento recibido en inventario del mismo objeto o en Yang. El VNUM del Yang
en este servidor es 1. El protocolo no trae un identificador único de recibo;
premios simultáneos del mismo tipo pueden volver ambigua esa correlación.

La prueba del Samsung usa dos personajes ordinarios temporales, cofre inicial,
equipo +5 y enemigos naturales de Shinsoo. Comprueba recogida por interfaz,
retirada del suelo junto a recompensa, bloqueo de movimiento por el modal,
Atrás/Z, muerte con PHASE_DEAD y GC_DEAD, rechazo temprano y resurrección con
vida positiva. Una nueva sesión compara todos los objetos, cantidades, sockets,
atributos y Yang esperados, además del equipo +5. La poción consumida al revivir
se contabiliza aparte del premio recogido. Las cuentas/personajes/índices y
cachés temporales se retiran por el protocolo normal; la marca QA se elimina.

Pasaron **35 contratos CTest** y **106 comprobaciones Python**. El contrato de
acciones también se ejecuta como binario ARM64 en el Samsung contra un peer
cifrado local: propiedad, alcance, recepción de objetos y Yang, desaparición sin
recompensa, reutilización de VID, fase de muerte, reinicio sin HP ficticios,
paquetes malformados, límite y limpieza. Los dos contratos de combo se repiten
en el teléfono. Los tres ejecutables temporales se retiran. No contactan con
el servidor LAN.

Compilan PC completo y Android ARM64/x86_64. Se auditan 116 bibliotecas ELF,
páginas de 16 KiB, cierre de dependencias y bytes del APK. La regresión del
combo conserva 24 fuentes originales, diez clips, 80 reconstrucciones y 16
conjuntos de ocho animaciones dentro del presupuesto. Se revisan cinco
capturas del APK final: suelo, recompensa, muerte, resurrección y reentrada.

Desde `metin2-local`, con los compiladores y dependencias anteriores:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py pc
python -B proyecto-multiplataforma/herramientas/build.py android --apk
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/world_actions_live_smoke.py
python -B proyecto-multiplataforma/herramientas/world_actions_native_smoke.py
python -B proyecto-multiplataforma/herramientas/combo_native_smoke.py
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/verificar_recursos_combo.py
# Solo después de inspeccionar las cinco capturas finales:
python -B proyecto-multiplataforma/herramientas/verificar_hito20.py --capturas-revisadas
python -B proyecto-multiplataforma/herramientas/entregar_hito20.py
```

El informe congelado es `verificacion/hito-20.json`; la entrega exacta se guarda
en `entregas/hito-20/LEEME.md`, con fuentes, APK y hashes. La reconstrucción
utiliza las seis dependencias históricas indicadas allí; materiales y clips
compartidos ya están incluidos en las fuentes. No se cambian los paquetes o
pruebas congelados de los hitos anteriores.

Alcance pendiente: reinicio en ciudad y cambio automático de mapa, modelos 3D
de objetos del suelo, reparto de grupo, otras clases/armas, habilidades,
PvP/metines, combate remoto, efectos y mundo completo. Solo guerrero masculino
y enemigos del mapa inicial recibieron esta prueba física. Los frontends PC y
Android siguen separados sobre componentes comunes. No se desplegó ni reinició
el servidor o el cliente PC instalado.
