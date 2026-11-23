# Hito 95 · Búsqueda por nombre en Android

Abre el inventario y toca **Buscar objeto**. Escribe un nombre o parte de él. Mayúsculas y tildes son opcionales. Por ejemplo, `POCION` encuentra **Poción Roja (P)**.

La búsqueda usa todas las páginas de la mochila y respeta la categoría activa. El inventario salta a la primera página con resultados cuando la actual no tiene coincidencias. Cada objeto conserva su casilla y **Borrar** quita el texto de búsqueda.

También puedes abrir el campo con **/** en un teclado físico o con **X** en un mando. El texto se conserva durante la sesión y se limpia al salir del personaje.

En el Samsung SM-S731B se verificó que la lupa del teclado y **Atrás** devuelven el foco al inventario, que `ESPADA` salta a la página 2 y que `POCION` encuentra **Poción Roja (P)** en la página 1. También se comprobaron el filtro de categoría combinado y el borrado de la consulta. Los objetos y el contador de acciones de inventario conservaron sus valores. Se retiraron el personaje y el acceso temporales.

La versión 0.95.0 quedó instalada en el Samsung. Pasaron 421 pruebas Python y se omitió una. El APK firmado superó la verificación de bibliotecas para ARM64 y x86-64.

[Captura con teclado](build/telefono/hito-95-teclado-busqueda.png) · [Captura del resultado](build/telefono/hito-95-resultado-busqueda.png)

[APK de Android 0.95.0](entregas/Metin2-Base-Android.apk)
