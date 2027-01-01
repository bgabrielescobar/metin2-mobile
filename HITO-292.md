# Hito 292 · Inventario y comercio en Samsung

[Avance total](AVANCE-PORT.md) **81 %**, dos puntos más con los mismos 25 criterios. Inventario, equipo y consumibles y Tiendas y economía NPC pasan de 3 a 4 por la comprobación del flujo principal en hardware y el contraste con las fuentes de PC.

[APK 1.0.249, código 351](build/qa294/1.0.249.apk) · [Firma](build/qa292b/apk-verify.log) · [SHA-256 instalado](build/qa292/samsung249/installed.sha256)

![Oferta de dos brazaletes por 950 Yang en el Samsung](build/qa292/samsung249/npc-inventario-venta.png)

La versión 1.0.249 deja visibles los iconos al marcar objetos y desglosa la oferta por casilla, nombre y cantidad. Se volvieron a verificar [la venta completa](build/qa292/samsung249/result.json) y [los consumibles](build/qa292/cons249/result.json) en el teléfono con los mismos resultados. El [informe comparativo](build/qa292/parity.json) recoge las cuatro pruebas físicas de ambas versiones.

## Venta por lote

En la mochila de una tienda NPC, toca el objeto y pulsa **Marcar**. **Quitar** retira una pila y **Limpiar** las desmarca todas. **Vender** pide el precio de las pilas marcadas. Sin marcas se usa el objeto seleccionado. Cancelar conserva las marcas. Al confirmar se comprueban las casillas, cantidades, atributos, piedras, vigencia y número de oferta. La operación termina cuando el servidor confirma el resultado, retira todas las pilas y abona el importe.

La aplicación admite hasta ocho pilas completas por oferta en las primeras 256 casillas. El cliente PC admite 45 mediante varios mensajes. El cliente móvil usa la variante de una sola petición de cotización que acepta el servidor. No se habilitaron ventas remotas, monedas especiales ni la selección de una página completa.

## Verificación física

Samsung SM-S731B, Android ARM64, 2340 × 1080, servidor LAN aislado y personajes temporales. Se probaron dos recorridos con el APK 1.0.248.

| Prueba | Resultado |
| --- | --- |
| [Tienda y mochila](build/qa292/samsung248/result.json) | 26 artículos, 14 iconos distintos y ninguna imagen ausente. Dos compras de 500 Yang. Equipar, desequipar y mover el brazalete a la última casilla de la primera página. Se canceló una compra y una oferta antes de vender dos brazaletes por 950 Yang. Tras ampliar y ordenar, 110 casillas y 4950 Yang persistieron al volver a entrar. |
| [Consumibles](build/qa292/cons248/result.json) | Cancelación sin consumir, cofre de aprendiz, pociones de vida, maná y movimiento. Vida 760/760, maná 260/260, velocidad de 110 a 120. Bloqueo de uso con recursos llenos y de cofre por nivel. Reingreso sin pérdida de objetos ni Yang. |

Se completaron 11 y 5 operaciones respectivamente, sin rechazos ni tiempos agotados. El [comparador](herramientas/commerce_parity.py) verifica identificadores y campos de paquetes, comandos y resultados persistidos. El contraste se hizo con las fuentes de PC y el servidor, sin ejecutar el cliente gráfico de PC. La nota 4 corresponde al alcance principal, no certifica todas las variantes.

[Pruebas nativas](build/qa292b/ctest.log) · [Pruebas de Python](build/qa292b/regression.log) · [Limpieza](build/qa292/cleanup.txt)
