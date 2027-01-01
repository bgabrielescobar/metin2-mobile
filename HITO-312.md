# Hito 312 · Jade Imperial

La edición móvil 1.0.270 (372) conserva las ilustraciones, los retratos, las piezas de equipo y la geometría táctil del proyecto. El sello de jade, las nubes, los remates de bronce, la espada y el joystick son diseños propios. El jade indica selección, la laca roja identifica el ataque y los marcos oscuros separan texto y escena.

[Galería local con dos resoluciones](entregas/Jade-1.0.270/galeria.html) · [Combate](entregas/Jade-1.0.270/combate.png)

## Instalación

Elige solo la variante correspondiente al servidor LAN. Ambas usan el mismo paquete y versión. La entrega anterior se conserva por separado.

- [APK del proyecto para 192.168.0.8](entregas/Jade-1.0.270/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.270/Metin2-Base-Android.apk.sha256). Firma e integridad ZIP verificadas. No se probó la conexión a esta dirección porque el PC cambió de IP.
- [APK probada para 192.168.0.3](build/qa312/Metin2-Base-Android.apk) · [SHA-256](build/qa312/Metin2-Base-Android.apk.sha256). El servidor temporal se cerró tras las pruebas. Los 12.988 archivos comunes coinciden en CRC, tamaño y compresión. Cambian la configuración de conexión y la firma del paquete.

## Validación

Se verificaron el acceso, la selección, la entrada al mundo, la apertura y cierre del inventario, la pausa, la reanudación y la salida a [2280 × 1080](build/qa312/ui.json) y [1920 × 1080](build/qa312/16x9/ui.json). En la primera revisión se detectó un fondo negro recortado en pausa. La versión final usa una capa translúcida que cubre la pantalla. El [ataque mantenido](build/qa312/attack.json) envió cuatro golpes, recibió tres paquetes de daño al objetivo y pasó la reentrada. Se retiraron las cuentas de prueba y se restauró la configuración temporal.

[Avance estimado](AVANCE-PORT.md) **87 %**. Falta comprobar el tema en el Samsung, las ventanas secundarias y el rendimiento sostenido de esta versión.

## Recursos y mantenimiento

[Generador vectorial](herramientas/jade.cjs) · [Dibujo de controles](plataformas/android/JadeUi.inc) · [Recorrido Android](herramientas/jade_live_smoke.py). El atlas RGBA de 1024 × 640 ocupa 2,5 MiB antes de la compresión. El proyecto incluye el archivo generado y lo empaqueta sin depender de Node. Para regenerarlo con Node y @resvg/resvg-js 2.6.2 disponibles, ejecuta `node herramientas/jade.cjs`. Los paneles se dividen en nueve partes y los botones en tres para conservar los extremos.
