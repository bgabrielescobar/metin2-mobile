# Hito 313 · Jade Imperial · Sable de luna

Android 1.0.271 (373) · [Galería de 18 capturas](entregas/Jade-1.0.271/galeria.html) · [Avance estimado](AVANCE-PORT.md) **87 %** (+0).

## Interfaz

El botón de ataque usa un sable curvo de acero azul con un arco de corte. Las barras distinguen vida, maná y experiencia mediante un corazón, una gota y una estrella. El relleno se recorta según el valor de cada recurso y conserva el indicador de daño reciente y el destello al ganar experiencia. La barra de resistencia sigue visible.

[Estado](entregas/Jade-1.0.271/estado.png) reúne el retrato, los atributos, sus controles y las cifras de combate. [Habilidades](entregas/Jade-1.0.271/aprendida.png) confirma el aprendizaje cuando el servidor actualiza el nivel. [Misiones](entregas/Jade-1.0.271/misiones.png) muestra los filtros y el estado sin entradas. Los paneles grandes comparten remates y un paisaje de montañas. Las ilustraciones propias se generan con [jade.cjs](herramientas/jade.cjs) en un atlas de 1024 × 896, 3,5 MiB RGBA y 793.435 bytes comprimidos en la APK.

## Pruebas

- [2280 × 1080](build/qa313/ui.json) con guerrero de nivel 5. Se verificó la mejora de la primera habilidad de nivel 0 a 1 con cuatro puntos iniciales y tres finales.
- [1920 × 1080](build/qa313/16x9/ui.json) con personaje nuevo sin doctrina. En ambas resoluciones se recorrieron Estado, Habilidades, Misiones, los tres filtros, inventario, pausa, reanudación y salida.
- [Primer intento](build/qa313/attack-early.json) con muerte del objetivo antes del cuarto contacto. [Repetición](build/qa313/attack.json) con cuatro ataques enviados al mantener pulsado, dos paquetes de daño al objetivo y reentrada comprobada. [Captura con EXP al 24 %](entregas/Jade-1.0.271/combate.png).
- Se cerraron el emulador y el servidor temporal y se restauró la configuración de QA. Quedan el Samsung, la estabilidad prolongada y la revisión de ventanas secundarias. No se han recorrido todos los diálogos del juego.

## APK por servidor LAN

Instala únicamente la variante que corresponda a tu servidor. Ambas mantienen la misma versión. La configuración habitual del proyecto sigue en 192.168.0.8.

- [192.168.0.3](build/qa313/Metin2-Base-Android.apk) · [SHA-256](build/qa313/Metin2-Base-Android.apk.sha256). Probada en el emulador.
- [192.168.0.8](entregas/Jade-1.0.271/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.271/Metin2-Base-Android.apk.sha256). Firma e integridad ZIP verificadas. Coinciden los 12.988 archivos comunes en CRC, tamaño y compresión. Se cambió el destino LAN y se volvió a firmar. No se probó la conexión a esta IP.
