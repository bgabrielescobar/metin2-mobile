# Hito 14 — uso de objetos desde Android

Android **0.14.0 instalado y verificado** en el Samsung SM-S731B, ARM64/API 36, pantalla de 2340 × 1080. Código de versión 15. x86_64 está compilado y auditado. Se revisaron las cinco capturas del recorrido aprobado. La certificación del APK exacto está en `verificacion/hito-14.json`, con `physical_consumables_verified: true`. No se reutiliza la prueba de inventario de la versión anterior.

## Cómo se usa

Abre **Inventario** y selecciona un objeto. El primer botón conserva **Equipar / Desequipar** para el equipo y cambia a **Abrir** para cofres o **Usar** para los consumibles compatibles. Se muestra el nombre y que se gastará **una unidad**. Confirmar envía la solicitud; Cancelar o Atrás vuelve al inventario sin enviarla. La ventana, botones, casillas, iconos y tipografía utilizan los recursos originales del juego.

Esta fase admite cofres de tipo `ITEM_GIFTBOX`, pociones de vida/maná normales, instantáneas y continuas, y consumibles de tipo `USE_ABILITY_UP` como las pociones de movimiento/ataque. El catálogo `m2item-labels-v3` conserva los 5593 nombres españoles, iconos, tamaños y máscaras de equipo; añade el uso compatible y el nivel mínimo, derivados del prototipo actual. Los pergaminos que requieren otro objeto, teletransporte, libros y objetos de misión necesitan sus propias ventanas y permanecen fuera de esta acción.

Se comprueba el nivel requerido y que no haya tienda/diálogo abierto. Las pociones de recuperación no se envían cuando vida/maná ya están completos o la recuperación pendiente los cubre. El servidor conserva la decisión definitiva sobre nivel, espacio, estado, efectos y recompensas. Los niveles superiores del cofre de aprendiz conservan sus requisitos existentes; Android no los elimina.

## Protocolo y conservación

La solicitud original `CG_ITEM_USE`, encabezado `0x0501`, mide siete bytes: encabezado/longitud de 16 bits y posición con ventana de ocho bits y casilla de **16 bits**. Las casillas altas no se truncan a BYTE. Solo se aceptan posiciones desbloqueadas de la mochila principal; el equipo y otros inventarios usan sus acciones específicas.

La confirmación conserva una copia de todos los detalles del objeto seleccionado. Antes de enviar, el núcleo comprueba de nuevo posición, vnum, cantidad, flags, seis sockets y siete atributos. Una modificación del objeto mientras se muestra la confirmación impide usar una selección desactualizada. Solo puede haber una operación de inventario pendiente.

Enviar al socket no reduce la cantidad ni aumenta vida/maná localmente. El consumo se registra al recibir la disminución de una unidad del mismo objeto, conservando sus detalles, o la retirada de la última unidad. Recibir Yang o un objeto distinto no basta para confirmar. Las recompensas y estadísticas se muestran a partir de los paquetes originales del servidor. Si no llega consumo confirmado en seis segundos, se libera la operación con un aviso; no se vuelve a enviar automáticamente ni se inventa un resultado satisfactorio. Los efectos pueden llegar antes o después de la actualización de inventario.

## Verificación

Pasaron **24 contratos CTest**, incluidos los escenarios cifrados de inventario/comercio anteriores y el nuevo escenario de consumo. Se comprueban casilla 269 con posición de 16 bits, copia desactualizada, solicitudes repetidas mientras hay una pendiente, cantidad sin cambio al enviar, recompensa ajena que no confirma, disminución de una unidad, retirada de la última, reutilización de casilla con otro vnum y falta de respuesta sin éxito ficticio ni reintento.

Hay **81 comprobaciones Python**: 61 de propiedad/recuperación del mundo, ocho del inventario, seis del nuevo helper de consumibles y seis del catálogo. Las bibliotecas del APK se auditan como antes: 116 ELF de ARM64/x86_64, alineación de 16 KiB y dependencias completas; doce PCK y los modelos/33 clips originales.

La prueba `herramientas/consumables_live_smoke.py` utiliza dos personajes normales temporales propios. Solo el personaje NPC recién creado y todavía no seleccionado recibe 10000 Yang y comienza con 1 HP/1 MP mediante UPDATE condicionado a toda su identidad. No se cambian personajes existentes ni se usan órdenes GM. El cofre y sus recompensas se obtienen por el flujo normal del juego. Se comprueban cancelación, todas las recompensas del primer cofre, uso de pociones, recuperación y velocidad recibidas, guardas de nivel/recuperación y ausencia de movimiento del personaje durante la ventana. Después se vuelve a entrar por el protocolo normal para comparar todos los objetos, Yang y capacidad; se retiran personajes, índices, objetos, cuentas y cachés mediante borrado normal.

El recorrido aprobado confirmó **cinco operaciones** —una sincronización y cuatro consumos— con cero rechazos y cero tiempos de espera agotados. Se canceló primero la apertura sin enviar USE. El cofre entregó el siguiente baúl, espada +5, armadura +5, 20 pociones rojas, diez azules, cinco verdes y cinco moradas. Después de consumir una roja, una azul y una morada quedaron **19/9/5/4** pociones y los otros tres objetos. La velocidad pasó de **100 a 110**. Tras las pociones y la recuperación normal, los puntos recibidos llegaron a **760/760 HP y 260/260 MP**; volver a pulsar Usar no gastó más unidades. El siguiente cofre mostró «Requiere nivel 10». El saldo permaneció en **10000 Yang**, con 90 casillas/rango 0. Una nueva sesión recibió exactamente los siete objetos restantes, cantidades, sockets, atributos, Yang y capacidad. Las dos cuentas, personajes, objetos, índices y cachés temporales quedaron retirados y la marca QA se eliminó. También se comprobaron de nuevo selección/vida de enemigo, acercamiento/catálogo/cierre de comerciante y la posición confirmada por MAIN nuevo.

Desde `metin2-local`, con el servidor local activo y el teléfono conectado/desbloqueado:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py android --apk --sdk C:\Users\Usuario\AppData\Local\Android\Sdk
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise --sdk C:\Users\Usuario\AppData\Local\Android\Sdk
python -B proyecto-multiplataforma/herramientas/consumables_live_smoke.py --sdk C:\Users\Usuario\AppData\Local\Android\Sdk
```

El verificador `herramientas/verificar_consumibles_entrega.py --capturas-revisadas` solo certifica el APK exacto después de reunir la auditoría y las pruebas físicas. Sin esa opción conserva el estado pendiente. La ejecución de la prueba se hace sin toques ajenos en el teléfono.

## Pendiente

La prueba física cubre el primer cofre de aprendiz y pociones concretas en un guerrero de nivel uno; no certifica todos los cofres o subtipos. Los efectos sobre las estadísticas son del servidor; partículas, sonidos y un HUD de efectos con duración todavía no están portados. La apariencia 3D equipada y el combate continúan pendientes, junto con dividir pilas, venta múltiple, almacén, objetos/materiales del mapa y las ventanas de sistemas personalizados.

No se modifican ni se recompilan para despliegue el servidor o el cliente PC. Para esta prueba se arrancó la instalación local que estaba apagada. Los límites y reglas del inventario/comercio del hito 13 se conservan, incluido el bloqueo de ventas desde las casillas 256–269 por el truncado heredado del servidor. La guía de entrega y los hashes quedan en `entregas/hito-14/LEEME.md` al finalizar la certificación.
