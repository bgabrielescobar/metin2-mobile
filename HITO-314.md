# Hito 314 · Maestros de doctrina

Android 1.0.272 (374) · [Galería de 14 capturas](entregas/Jade-1.0.272/galeria.html) · [Avance estimado](AVANCE-PORT.md) **87 %** (+0).

## Cómo elegir una doctrina

Desde el nivel 5, abre **Personaje → Habilidades** con un personaje sin doctrina. Verás las dos opciones de tu clase, la capital de tu imperio y las coordenadas de los maestros. Al tocar una opción, el personaje se acerca al maestro si está a la vista del cliente. Si todavía está fuera de alcance, puede hacer falta volver a pulsar al llegar. Desde otro mapa, el panel indica a qué ciudad ir.

Puedes leer la oferta y elegir **Más tarde**. Si vuelves y el maestro tiene varias misiones, selecciona el entrenamiento. **Empezar** confirma la elección. El servidor concede los puntos y habilita las habilidades. Los diálogos y las tiendas de los personajes no jugadores usan el marco de Jade Imperial.

## Pruebas con servidor aislado

[Prueba de Android](herramientas/doctrine_live_smoke.py) en emulador con dos guerreros temporales de nivel 5 en Yongan. La preparación fija el nivel y la posición inicial. La doctrina y el aprendizaje se obtienen jugando.

| Recorrido | Resolución | Resultado tras volver a entrar |
| --- | --- | --- |
| [Fuerza corporal](build/qa314/d1b.json) | 1920 × 1080 | Corte de tres maneras, nivel 1. Quedan 3 de 4 puntos. |
| [Lucha mental](build/qa314/d2b.json) | 2280 × 1080 | Pulso espiritual, nivel 1. Quedan 3 de 4 puntos. |

En ambos casos se aplazó la elección, se comprobó que el personaje seguía sin doctrina y se eligió el entrenamiento al volver. Fuerza corporal comenzó a 700 unidades del maestro. Se confirmó la persistencia de la doctrina y la habilidad al reconectar.

En la [primera aceptación directa](build/qa314/d1.json) se necesitó [recuperar la limpieza](build/qa314-recovery.json) del personaje temporal. La prueba ya registra el nivel inicial y reconoce el menú de tres opciones que apareció en el [primer reintento](build/qa314/d2.json). Las dos ejecuciones finales retiraron sus datos. [Cierre del servidor](build/qa314/cleanup.log) con cero cuentas, personajes e índices. Se eliminó el emulador temporal y se restauró la configuración de red de pruebas.

[Comprobación de maestros](herramientas/check_teachers.py) con los archivos de misiones, los tres mapas y el catálogo de actores de la APK. Coinciden las 24 combinaciones de clase, doctrina e imperio. Falta jugar las demás clases y capitales, comprobar rutas largas y repetir en el Samsung. Progresión sigue en 3 de 4 puntos.

## APK por servidor LAN

- [192.168.0.3](build/qa314/Metin2-Base-Android.apk) · [SHA-256](build/qa314/Metin2-Base-Android.apk.sha256). Probada en el emulador.
- [192.168.0.8](entregas/Jade-1.0.272/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.272/Metin2-Base-Android.apk.sha256). Dirección habitual del proyecto. Firma e integridad ZIP verificadas. Coinciden el CRC, el tamaño y la compresión de los 12.988 archivos comunes fuera de la configuración de conexión y las firmas. Conexión a esta IP pendiente de prueba.
