# Hito 94 · Filtros de inventario en Android

Abre el inventario y toca **Ver** para alternar entre **Todo**, **Equipo** y **Consumibles**. También puedes usar la tecla **F** o el botón **Y** del mando.

**Equipo** resalta las piezas equipables de la mochila y **Consumibles** resalta las pociones y los objetos de bonificación reconocidos por el catálogo móvil. El número debajo de cada pestaña indica cuántas pilas coinciden en esa página. Si la página actual carece de coincidencias, el filtro abre la primera que las tenga.

Los objetos conservan su casilla y los que quedan fuera del filtro se atenúan. **Todo** vuelve a mostrar el inventario completo.

La versión 0.94.0 quedó instalada y probada en el Samsung SM-S731B. El filtro saltó a una espada en la página 2 y luego a una pila de pociones en la página 1. La tecla F devolvió el filtro a Todo. Las casillas, las cantidades y el contador de acciones de inventario conservaron sus valores durante la prueba. Se retiraron el personaje y el acceso temporales.

Pasaron 421 pruebas Python y se omitió una. El APK firmado superó la verificación de bibliotecas para ARM64 y x86-64.

[Captura de Equipo](build/telefono/hito-94-equipo.png) · [Captura de Consumibles](build/telefono/hito-94-consumibles.png)

[APK de Android 0.94.0](entregas/Metin2-Base-Android.apk)
