# Hito 332 · Jade 1.0.286 · Mascotas, pesca, minería y taller

[APK para la LAN del PC](entregas/Jade-1.0.286-LAN-PC/Metin2-Base-Android.apk) · [Galería del Samsung](build/qa332/galeria.html) · [Resultados](build/qa332/review.json) · [Avance](AVANCE-PORT.md)

## Cómo usar las novedades

En **Aventura → Mascotas**, invoca al compañero, pulsa **Entrenar** y elige una habilidad activa aprendida con las flechas. El botón **Auto** indica si la mascota puede usar esa habilidad por su cuenta. Tócalo para alternar entre **Sí** y **No**. El servidor guarda la elección por mascota y por habilidad. La pantalla indica cuánta energía cuesta cada una. El botón desaparece al confirmar un gasto, al seleccionar la pasiva o si el compañero no está activo.

En **Aventura → Oficios**, el botón de cebo conserva el recuento de la primera pila utilizable. La línea de pesca suma los cebos de las casillas disponibles de la mochila. El cebo ya colocado en la caña queda fuera de esa cifra.

La sección de minería muestra la distancia y el producto de la veta más cercana. Al empezar a extraer aparece el número de golpes indicado por el servidor. El tiempo es aproximado. Si el mineral aparece en el suelo, usa **Recoger**. El servidor decide si cae mineral y cuánto se obtiene.

## Pruebas en el Samsung SM-S731B

El servidor local utilizó personajes temporales con nivel, posición y materiales de prueba. Las acciones se realizaron mediante controles táctiles. La base aislada terminó sin cuentas ni personajes. Se retiraron los permisos temporales de prueba y los reenvíos de puertos, y se restauró la configuración previa del servidor.

| Versión | Prueba | Resultado tras volver a entrar |
| --- | --- | --- |
| 1.0.285 | [Caballo y mascotas](build/qa332a/pets/result.json) | Se dibujaron las cinco mascotas. Umbría dejó de aparecer al salir y se pudo volver a invocar a Colmillo. |
| 1.0.285 | [Pesca](build/qa332a/river/result.json) | Una lucioperca en el primer lance y 11 cebos restantes al recoger. Se comprobó el pez guardado. |
| 1.0.285 | [Minería](build/qa332a/north/result.json) | El personaje pasó de 14,18 a 2,11 m de la veta. Al tercer intento recogió 26 unidades de tronco fósil y conservó las 26. |
| 1.0.285 | [Taller](build/qa332a/craft/result.json) | Fabricó 100 unidades de Agua Joven. Quedaron ingredientes para otra tanda. Se bloqueó una receta sin existencias suficientes. |
| 1.0.285 | [Entrenamiento](build/qa332a/training/result.json) | Instinto feroz y Zarpazo en rango 2. Quedaron 500.000 Yang, 3 esencias y 6 puntos. También se probaron cancelación y saldo insuficiente. |
| 1.0.285 | [Pergamino de la Guerra](build/qa332a/refine/result.json) | Una espada +0 pasó a +1 por 600 Yang. Se verificaron el equipo y el saldo. |
| 1.0.286 | [Auto y herramientas](build/qa332b/auto/result.json) | Se cambiaron las tres habilidades de Colmillo. Zarpazo siguió en modo manual y las otras dos en automático. Se repitió el entrenamiento. Con dos pilas, poner un cebo redujo el total de 17 a 16. Con el pico equipado se mostró una veta de oro a 29 m. |

## Contraste con PC y alcance

La [comprobación de datos y comandos](herramientas/field_pc_check.py) usa los archivos del cliente de PC y el servidor local. Abarca cinco mascotas, 20 habilidades, 15 costes de energía, cuatro precios de mejora, 20 cañas, 10 picos, tres cebos, 18 vetas y sus productos, los paquetes de pesca, extracción y mejora, y la receta de Agua Joven en dos artesanos. Se acepta la tilde de «Armonía» en Android. [Datos comparados](build/qa332/pc.json) · [Pruebas nativas en Windows](build/qa332/tests.log) · [Controles de Aventura](plataformas/android/FieldUi.inc).

Se probaron los flujos principales con una selección de herramientas y una mascota entrenada. Quedan fuera de la muestra las combinaciones de combate de las 15 habilidades activas, cada posible captura, las demás recetas y una sesión prolongada. Las pruebas utilizaron ADB por Wi-Fi con reenvío local. La conexión directa a la LAN queda pendiente.

## Entrega y avance

Versión 1.0.286, código 388, firma de depuración v2 y v3, ARM64 y x86-64. El paquete instalado al terminar apunta al PC en `192.168.0.3`. El servidor habitual conserva su configuración previa `192.168.0.8`. Se generó también la [APK para esa dirección](entregas/Jade-1.0.286/Metin2-Base-Android.apk). Las [tres variantes](build/qa332x/comparison.json) coinciden en código y manifiesto por SHA-256, y en tamaño, CRC y compresión de 12.988 entradas comunes. Para jugar directamente en la LAN, las direcciones del cliente y del servidor activo deben coincidir. [Firma, bibliotecas y 12.985 entradas conservadas](build/qa332x/package.log) · [SHA-256](entregas/Jade-1.0.286-LAN-PC/Metin2-Base-Android.apk.sha256).

El área de monturas, mascotas y oficios pasa de 3 a 4 puntos por la comprobación física y el contraste con PC, junto con las [pruebas montadas anteriores](HITO-331.md). El avance estimado pasa de **94 % a 95 %**. Queda un punto en cada área de entorno gráfico, progresión y misiones, chat y audio, PvP y guerras, y rendimiento, estabilidad y distribución.
