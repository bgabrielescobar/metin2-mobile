# Hito 21 — Android 0.21.0: palanca y acciones táctiles

Instalado y probado en Samsung SM-S731B. La palanca fija de la izquierda mueve
al personaje en relación con la cámara; su zona central evita movimientos por
pequeños temblores. Desplazarla más aumenta la intensidad hasta la velocidad
normal, sin aceleración diagonal. Soltarla detiene al personaje. Se inicia en
modo correr; el botón Caminar permite cambiarlo.

**Atacar**, fijo a la derecha, conserva el ataque básico y los combos por
pulsación de guerrero con espada. Si no hay enemigo seleccionado, pide uno
cercano y espera su confirmación antes de atacar. **Objetivo** recorre los
enemigos cercanos. El ataque pausa el desplazamiento manual durante el golpe
o acercamiento; mantener la palanca permite volver a caminar al terminar.
Las habilidades todavía no tienen botones ni ejecución en este port.

Cada dedo conserva su función por identificador. Puedes sostener la palanca
y pulsar ataque con otro dedo, o mover la cámara con uno/dos dedos adicionales.
Levantar un dedo de cámara no suelta la palanca y soltar la palanca no genera
un clic sobre el terreno. Los gestos perdidos, duplicados, inválidos o cancelados
no dejan movimiento sostenido. Inventario, diálogos, recogida, muerte, cambio
de tamaño y cierre de sesión cancelan los controles de movimiento. Se corrigió
una cancelación demasiado amplia que interrumpía el botón de cerrar inventario.

El movimiento comprueba los atributos originales del terreno con pasos cortos
y barrido, sin A* por cuadro ni cortes de esquina en diagonal. Puede deslizar
por un eje libre junto a una pared y salir de una casilla inicial bloqueada
hacia terreno libre. Solo se anuncian posiciones ya alcanzadas; se conservan
MOVE/WAIT, cadencia de red y correcciones recibidas. El servidor conserva la
autoridad sobre posición, velocidad y daño.

La interfaz reutiliza el atlas original de la barra: orbe metálico y botones
de espada. El disco de la palanca recorta sus esquinas mediante geometría de
dibujo; no se generaron ni reemplazaron imágenes. Los controles se anclan a los
bordes seguros, dejando margen adicional para las barras transitorias de
Android a izquierda o derecha. Permanecen separados del menú inferior.

Pasaron **36 contratos CTest** y **114 comprobaciones Python**. El nuevo
contrato compartido comprueba márgenes en cuatro tamaños/aspectos, zona
central, límites, identificadores reordenados, palanca/ataque/cámara
simultáneos, zoom con tres dedos, liberación independiente, cancelación y
colisión. Este contrato y los dos de combos también pasaron como ejecutables
ARM64 en el Samsung, con fixtures cifrados locales y sin servidor LAN. Los
tres binarios temporales se retiraron.

La prueba física utiliza dos personajes ordinarios temporales. Comprueba
recorrido y tienda del NPC, movimiento de palanca, giro/zoom simultáneos,
parada sin deriva al soltar, parada al abrir inventario y cierre de la ventana.
Una conexión nueva recibe del servidor la posición final. En la zona de
enemigos comprueba cambiar objetivo, quitarlo, selección automática al atacar
y dos golpes enlazados con otro dedo mientras se sostiene la palanca. Ambos
movimientos se dibujan con cuerpo/arma sincronizados y daño real recibido.
La reentrada conserva espada/armadura +5 y deja controles/combos vacíos.
Las dos cuentas/personajes/índices/cachés temporales y la marca QA se retiran
por el protocolo normal, sin reiniciar ni desplegar el servidor.

Se revisaron cinco capturas finales. Pasaron arranque, teclado, Atrás y
reanudación del APK exacto. Compilan PC completo y Android ARM64/x86_64; se
auditan 116 bibliotecas ELF, páginas de 16 KiB, dependencias y bytes del APK.
La regresión de poses conserva 24 fuentes originales, diez clips, 80
reconstrucciones y 16 conjuntos de ocho clips dentro de su presupuesto.

Desde `metin2-local`, con los compiladores y dependencias anteriores:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py pc
python -B proyecto-multiplataforma/herramientas/build.py android --apk
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/touch_controls_live_smoke.py
python -B proyecto-multiplataforma/herramientas/touch_controls_native_smoke.py
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/verificar_recursos_combo.py
# Tras inspeccionar las cinco capturas del APK final:
python -B proyecto-multiplataforma/herramientas/verificar_hito21.py --capturas-revisadas
python -B proyecto-multiplataforma/herramientas/entregar_hito21.py
```

Prueba congelada: `verificacion/hito-21.json`. Fuentes, APK y hashes exactos:
`entregas/hito-21/LEEME.md`. Las seis dependencias históricas se indican allí;
los materiales/clips compartidos están incluidos en las fuentes y el atlas
de controles ya pertenece a ETC.pck. Se conservan los paquetes y pruebas
congelados de hitos anteriores.

Alcance: palanca fija, botones de ataque básico y objetivo. Los botones A/Y del
mando y Espacio/Tab activan ataque/objetivo; sus ejes analógicos no están
portados. La prueba física cubre Samsung horizontal, guerrero masculino y
enemigos iniciales. Otras relaciones de aspecto se verifican por contrato.
Siguen pendientes habilidades, otras clases/armas, efectos, mundo completo
y los límites de mapas/recogida descritos en el hito 20. Los frontends PC y
Android continúan separados sobre componentes compartidos. No se desplegó
el cliente PC instalado.
