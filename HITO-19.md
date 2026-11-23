# Hito 19 — Android 0.19.0: combo básico de espada

Instalado y probado en Samsung SM-S731B, ARM64/API 36. **Atacar** conserva el
botón original y permite preparar una pulsación para el golpe siguiente dentro
de su ventana original. El combo básico de guerrero con espada de una mano
encadena hasta cuatro movimientos. Sin otra pulsación, termina el golpe actual.
Se muestran el número de golpe y «Siguiente listo» al aceptar una entrada.
Espacio/Enter y A del mando usan la misma acción.

Se portó la secuencia original tipo 0, índices 14–17, del cliente PC. El núcleo
compartido envía CG_MOVE/FUNC_COMBO desde la posición actual, sin desplazamiento
añadido, y concede un único CG_ATTACK en el instante de impacto. Comprueba orden,
ventanas, cadencia, recuperación, alcance y objetivo. Cancelar impide aprovechar
el permiso de un golpe antiguo o reiniciar la animación para saltar su espera.
Cambiar de objetivo, abrir inventario/diálogos, caminar, perder la sesión o quedar
sin vida interrumpe el combo. El servidor sigue calculando la vida y el daño.

Se conservaron PreInputTime, DirectInputTime, InputLimitTime y los impactos del
MSA. El cuarto golpe tiene HitData00 vacío: su impacto procede del evento
MotionEventType 4, a 0,659316 s. El tercer clip de la guerrera dura 1,166667 s,
frente a 1,066667 s del guerrero; se conservan ambos. El catálogo Android se
compara con esos tiempos del núcleo al cargar. La velocidad se fija para cada
movimiento con la estadística de ataque recibida, limitada al intervalo portado.

Son **diez clips** de esqueleto y diez trayectorias de mano, **1.173.376 bytes**
sin comprimir. Veinticuatro fuentes coinciden con PC.pck/pc2.pck. Los 21 archivos
del catálogo coinciden con el APK. Se compararon 678.897 vértices de poses con
el SDK original: error máximo 0,0000457764. Pasaron 80 reconstrucciones de
armadura/clip y los 16 conjuntos de ocho animaciones dentro del presupuesto.

Pasaron **34 contratos CTest** y **98 comprobaciones Python** del ámbito
afectado. Los contratos de ventanas y de intercambio cifrado también se
ejecutaron en el Samsung: cuatro movimientos, cuatro impactos, orden,
cancelación, recuperación y separación entre envío y vida recibida. No usan
cuentas ni el servidor LAN. Los ejecutables temporales se retiraron.

En el mundo LAN se abrió el cofre normal y se equiparon espada +5/armadura +5
en un personaje ordinario temporal de nivel 1. Se verificaron **dos golpes
encadenados**, dos movimientos de red y dos eventos de daño al objetivo. Ambos
clips se dibujaron con cuerpo/arma sincronizados. El objetivo dejó de estar
seleccionado y el resto se canceló. Su porcentaje final dejó de estar disponible;
esta prueba no certifica un evento GC_DEAD ni una muerte. Los movimientos 3 y 4
pasan las pruebas nativas, pero no se observaron contra un enemigo LAN en esta
sesión. La nueva entrada conservó el equipo; Volver vació contadores, entradas
preparadas y máscaras del combo. Las dos cuentas/personajes/objetos/índices y
cachés temporales y la marca QA se retiraron por el protocolo normal.

El verificador usa toques Android reales generados localmente en el teléfono
para respetar las ventanas breves. No ordena ataques directamente a la app.
Se revisaron cuatro capturas del APK final. La captura de acción muestra
«Golpe 2 / 4»; las máscaras de dibujo/sincronización conservan la evidencia de
ambos movimientos aunque una captura tarde en llegar. Se comprobó también el
recorrido/tienda del NPC, arranque, teclado, Atrás y reanudación.

El APK ocupa **321.277.429 bytes**. Compilan PC completo y Android ARM64/x86_64;
la auditoría de 116 bibliotecas ELF conserva cierre de dependencias, bytes del
APK y páginas de 16 KiB. No se modificó ni reinició el servidor o el cliente PC
instalado. Los frontends siguen separados sobre componentes compartidos.

Desde `metin2-local`, con los compiladores y dependencias anteriores:

```powershell
python -B proyecto-multiplataforma/herramientas/combo_assets.py
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py pc
python -B proyecto-multiplataforma/herramientas/build.py android --apk
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/verificar_recursos_combo.py
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/combo_live_smoke.py
python -B proyecto-multiplataforma/herramientas/combo_native_smoke.py
python -B proyecto-multiplataforma/herramientas/verificar_hito19.py --capturas-revisadas
```

La entrega incluye los clips convertidos: no es necesario regenerarlos para
construir. La regresión numérica contra el SDK requiere los recursos originales
y los conversores offline de las fases 15 y 17. Solo el guerrero masculino se
observó físicamente; la guerrera pasa reconstrucción y los contratos de red.

Esta secuencia afecta a un objetivo seleccionado. Siguen pendientes variantes
largas de combo por habilidad, otras clases/armas, ataques de área/retroceso,
habilidades, PvP, metines tipo 2, combate remoto, efectos, recogida y resurrección.
Consulta `verificacion/hito-19.json` y `entregas/hito-19/LEEME.md`.
