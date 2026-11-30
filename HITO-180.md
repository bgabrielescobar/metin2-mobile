# Hito 180 · Subida gráfica de armaduras por fotograma

Android 1.0.140 reparte las transferencias de geometría, texturas y poses de la armadura local entre varios fotogramas. Comparte con los actores del mundo el límite de 2 MiB y ocho bloques por turno. El esqueleto de arco de los Ninjas se valida en el trabajo de CPU. La GPU reserva su buffer de pose dinámica al finalizar.

La armadura visible se conserva hasta que todas las transferencias terminan. En ese momento, el modelo nuevo toma el reloj de la animación activa y de sus transiciones compatibles. Un cambio de aspecto, una salida del mundo o la liberación de memoria pueden cancelar el trabajo y descartar la candidata. Cuando se pierde el contexto gráfico, los datos de la armadura publicada permiten reconstruirla.

El diagnóstico indica cuándo la transferencia está activa y cuántos bytes quedan. El límite por turno se aplica a las transferencias. El controlador gráfico todavía reserva cada buffer o textura completo en su primer bloque.

La versión queda en código. La compilación y la comprobación del cambio de armadura en Samsung siguen pendientes. La última entrega firmada documentada es la 1.0.136.
