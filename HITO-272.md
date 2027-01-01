# Hito 272 · Fabricación, perfeccionamiento y estabilidad

[APK 1.0.231](build/qa272/1.0.231.apk) · Código 333 · [Firma](build/qa272/apk-verify.log) · [Paquete](build/qa272/package.txt) · [Avance estimado](AVANCE-PORT.md) **73 %**

SHA-256 `7d521fef93fb08b3453b48024580b73636763003cd114c39bed4fbd048685bde`

## Aventura → Taller

**Fabricar.** Acércate al artesano y pulsa «Hablar con el artesano». En el caso del herbolario 20018, elige «Tradición de hierbas». El personaje debe tener al menos nivel 15. Revisa la receta, los materiales disponibles, el coste y la probabilidad. Pulsa «Preparar» y después «Fabricar ahora». El servidor puede consumir los ingredientes incluso si falla el intento.

**Perfeccionar.** Lleva el equipo en la mochila, acércate al herrero normal 20016 y elige «Perfeccionar». Selecciona la pieza y pulsa «Consultar coste». El servidor devuelve el resultado previsto, los materiales, el precio y la probabilidad. Puedes cancelar antes de pulsar «Mejorar ahora». El fallo puede destruir la pieza. Si se pierde la confirmación, comprueba el inventario antes de repetir.

## Pruebas en Android

Se utilizó Android 14 x86_64 con 1 GiB de RAM emulada y personajes temporales de nivel 40. Se verificaron la instalación, las bibliotecas de ambas arquitecturas, los 8026 archivos regionales y las 84 pistas montadas.

- [Fabricación](build/qa272/jugo.json). Se consumió una flor 50721 y se recibió un jugo 50801. Probabilidad 100 %, coste 0 Yang y saldo final de 100.000. El resultado persistió al reconectar. [Receta](build/qa272/jugo/party-bench-recipes.png) · [Confirmación](build/qa272/jugo/party-bench-quote.png) · [Resultado](build/qa272/jugo/party-bench-success.png).
- [Perfeccionamiento](build/qa272/estabilidad.json). La espada +0 de la casilla 33 pasó a +1 con una probabilidad indicada del 90 %. Tras las cancelaciones y una mejora, el saldo pasó de 100.000 a 99.400 Yang. Se comprobaron la espada y el saldo al volver a entrar. [Elección](build/qa272/estabilidad/party-bench-smith.png) · [Precio y riesgo](build/qa272/estabilidad/party-bench-quote.png) · [Resultado](build/qa272/estabilidad/party-bench-success.png).
- [Seis pruebas nativas](build/qa272/native.log) y [470 de regresión](build/qa272/regression.log) aprobadas. Se comprobaron las 107 recetas de cuatro artesanos con inventarios simulados, pilas divididas y exclusión de equipo puesto. En el servidor se probó una receta de principio a fin.
- La primera automatización eligió el diálogo del biólogo y después esperó un estado incorrecto. Se corrigieron el menú de prueba y los estados esperados. Las dos sesiones finales confirmaron la retirada de las cuentas y del acceso de pruebas. La [base temporal](build/qa272/cleanup.txt) quedó vacía y se cerró.

## Estabilidad

En 308 segundos se completaron 29 ciclos de consulta y cancelación de la mejora, alternando Taller y Oficios. El contador de dibujo avanzó entre todas las muestras. El PSS representa la memoria del proceso con la parte proporcional de memoria compartida. Estos datos son muestras puntuales y no miden los FPS ni el pico absoluto.

| Segundos | PSS (MiB) | Dibujos del personaje |
| ---: | ---: | ---: |
| 1.1 | 204.4 | 335 |
| 46.3 | 215.7 | 2828 |
| 90.0 | 212.0 | 5331 |
| 133.2 | 212.4 | 7796 |
| 174.7 | 212.5 | 10252 |
| 215.4 | 211.8 | 12675 |
| 256.3 | 203.2 | 15117 |
| 297.3 | 203.0 | 17570 |
| 308.0 | 203.1 | 18197 |

## Límites y mantenimiento

Faltan los pergaminos y herreros especiales, las pruebas en vivo con recetas de varios materiales y los fallos aleatorios, sesiones de varias horas y la validación en teléfono ARM64 físico. Las áreas de inventario, oficios y rendimiento conservan 3 de 4 puntos según la escala del proyecto.

Para sincronizar los catálogos tras cambiar cube.txt o item_proto.txt, ejecuta `python herramientas/workshop_assets.py` y recompila. La opción `--check` detecta diferencias sin cambiar archivos. El programa de prueba `herramientas/workshop_live_smoke.py` utiliza `--craft --choice 1` para el artesano y `--seconds 300` para la prueba del herrero sobre la base aislada.
