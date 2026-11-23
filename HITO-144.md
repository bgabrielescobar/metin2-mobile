# Hito 144 · Misiones en Personaje, sin fondo negro, selección y creación originales

## Misiones dentro de Personaje

- La ventana de Personaje tiene tres pestañas: **Estado**, **Habilidades** y **Misiones**.
- La pestaña Misiones contiene el diario completo: filtros, fijar, carta, detalles, objetivos e ir al objetivo, dentro de la misma ventana.
- La X cierra la ventana desde cualquier pestaña.

## Sin fondo negro

- La ventana de Personaje y el inventario ya no oscurecen el resto de la pantalla.
- El viaje a un lugar de misión y los cambios de mapa ya no muestran una pantalla negra. Se ven el fondo de inicio y la animación original de carga (`intro/loading/00`–`23`), con el aviso encima.
- «Entrando al mundo» también usa ese fondo y esa animación.

## Selección de personaje como el original

Sigue `selectcharacterwindow.py`:

- Fondo original del patio, sin brasas, viñeta ni logotipo.
- Arriba a la izquierda, el nombre de la clase con su kanji (`locale/es/ui/select/name_*.sub`, «GUERRERO», etc.).
- Debajo, un tablero fino con:
  - Bandera y nombre del reino, y gremio.
  - Nombre, nivel y tiempo de juego en las casillas `parameter_slot` originales.
  - Barras de Vit/Int/Fue/Des con los colores originales (rojo, azul, rosa y morado), calculadas como `valor / 90`, como en el cliente de PC.
  - Botones **Entrar** (o **Crear personaje** en un espacio libre) y **Salir**.
- Un solo personaje en el centro del patio.
- Espadas de dragón abajo para recorrer los 4 espacios, también los vacíos, con «Espacio N / 4».

## Creación de personaje como el original

Sigue `createcharacterwindow.py`:

- Nombre de la clase con su kanji y un tablero con la descripción de la clase.
- Barras de los valores iniciales de Vit/Int/Fue/Des.
- Casilla **Nombre**. Con el teclado abierto, el tablero sube para que la casilla se vea.
- **Hombre** y **Mujer**, **Reino** y los botones **Crear** y **Cancelar**.
- Las espadas de dragón cambian de clase y el modelo se muestra en el patio.

Las vistas previas están en `build/hito144-previa/`.

## Verificación

- Las imágenes nuevas existen en `ETC.pck` y `locale.pck`, comprobado con `m2_asset_probe`.
- Si faltara alguna, se omite sin cerrar el juego.
- Compilación arm64-v8a y x86_64 sin avisos nuevos y 422 pruebas de Python superadas. La versión está fijada en 1.0.44.
- La prueba en el Samsung queda pendiente.

[APK de Android 1.0.44](entregas/Metin2-Base-Android.apk)
