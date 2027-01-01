# Hito 244 · Contacto de combate entre la escena y la interfaz

[APK 1.0.204, código 306](build/qa244/1.0.204.apk). SHA-256 `b6c2a2d4936ebdd8471dd753bd3a618f31d5fdce88d230fbb650c367e0c7f4a5`. Se verificaron las firmas v2 y v3, el ZIP y la coincidencia de ambas bibliotecas, los iconos y el catálogo con los archivos locales.

## Cambios

Después de dibujar la escena 3D, el cliente comprueba también si hay un contacto pendiente en la ventana original. Solo se hace si ya se dibujó el paso actual y el desplazamiento no puede cruzar el límite de la celda central. Junto a ese límite se conserva la actualización habitual para evitar cargar otra escena mientras se dibuja la interfaz. El método ContactDue consulta el estado sin consumir el golpe. Tick sigue resolviendo cada contacto una sola vez. El cliente de red vuelve a verificar el plazo, la elegibilidad y el alcance.

La [prueba de espada](compartido/tests/sword_combo_test.cpp) reproduce los intervalos perdidos en el hito 243, comprueba que dos consultas no dupliquen el impacto y distingue los dos contactos de las dagas. También cubre cancelación, tiempo inválido y contacto tardío.

## Pruebas

Pasaron las [cuatro pruebas nativas x86_64](build/qa244/native-android.json). La prueba de habilidades ofensivas falló inicialmente. Al repetirla falló la comprobación conjunta de ataque y selección al reaparecer un rival. Se separaron las dos condiciones y se espaciaron las solicitudes de objetivo de la prueba local para respetar el límite de 100 ms del cliente. La prueba corregida pasó. Los controles de duelo del juego siguen intactos.

Pasaron las [429 pruebas Python](build/qa244/final-python.log). La campaña Android utiliza el emulador x86_64 con Android 14, GPU del equipo, Vulkan desactivado y resolución de mundo de 800 × 450. No se probó la nueva APK en un teléfono físico ARM64.

### Primer recorrido con servidor local

La [prueba completa](build/qa244/combo.json) pasó. Hubo cuatro toques, tres entradas aceptadas en espera, cuatro movimientos con arma sincronizada y cuatro ataques enviados. Se recibieron dos paquetes de daño al objetivo y dos eventos de muerte de enemigos. Estas cifras no acreditan cuatro daños sobre el mismo enemigo. La reconexión conservó el equipo sin repetir ataques. Se eliminaron las dos cuentas temporales, el acceso de pruebas y el auxiliar de toques.

Los contactos ocurrieron a los 275,62, 275,82, 268,47 y 726,00 ms de sus respectivas animaciones. En el [registro](build/qa244/combo.log) no aparece phase=after_scene. Los cuatro contactos se resolvieron durante la actualización normal. [Captura del combate](build/qa244/npc-combo-golpe-4.png) y [reconexión](build/qa244/npc-combo-reentrada.png).

### Repetición y avance

La [segunda prueba](build/qa244/combo2.json) falló con COMBO_LINKED_DAMAGE_NOT_OBSERVED. El [registro](build/qa244/combo2.log) confirma que la comprobación nueva intervino en el primer contacto a 217,83 ms. Hubo un ataque enviado y un paquete de daño. Durante la observación se leyeron dos toques, un inicio y cero entradas en espera. La segunda pulsación no se encadenó. Las lecturas disponibles no permiten determinar el instante exacto de esa pulsación. Ambas cuentas y el auxiliar de toques se retiraron.

Tras los dos intentos se añadió al informe de futuras pruebas una serie limitada a 100 cambios de contadores de toque y combo. Los tiempos son de observación en el equipo, no de llegada al juego. La serie se probó con datos sintéticos. El siguiente diagnóstico es cotejar esos cambios con la hora de recepción de la entrada en Android y el tiempo de animación en el momento de solicitar el siguiente paso.

**Avance estimado del port completo de PC a Android, 61 % → 61 % (0 puntos porcentuales).** Hay un recorrido completo y una repetición fallida en esta APK. Combos conserva 2 de 4 puntos en el [desglose del avance](AVANCE-PORT.md).

### Comprobaciones finales

Pasaron las [430 pruebas Python](build/qa244/tests.log) al incluir el nuevo registro de toques. A 1280 × 720 se comprobaron [arranque, botones, Atrás y reanudación](build/qa244/smoke.json). La [medición del teclado](build/qa244/pan.json) mostró una separación de 56 píxeles en la [captura](build/qa244/teclado.png).
