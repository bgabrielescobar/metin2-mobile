# Hito 12 — acercamiento a NPC y catálogo de tienda

Android **0.12.0** añade interacción con los comerciantes visibles. Toca un NPC para seleccionarlo y pulsa **Hablar**, o vuelve a tocar su modelo: el personaje busca una ruta sobre el terreno original hasta quedar cerca y envía la interacción al servidor. Una nueva orden de caminar, otro objetivo, la X o Atrás cancelan el acercamiento. Hay un plazo máximo para alcanzar al NPC.

La tienda muestra los artículos, cantidades y precios recibidos del servidor. Tocar un objeto muestra su nombre en español, cantidad y precio; las casillas respetan el tamaño de los objetos. Conserva los marcos, botones, casillas e iconos originales. El catálogo es de consulta: **comprar y vender requieren el inventario real, todavía pendiente**. La ventana consume los toques y gestos para evitar que el personaje camine o la cámara gire mientras se usa.

También hay un lector de conversaciones de NPC: texto con saltos de línea, opciones y Continuar. Las páginas largas y las opciones se reparten en páginas; la respuesta usa el índice real de la opción. La X solo elige una opción identificada explícitamente como Cerrar/Cancelar/Salir; si la conversación requiere un control todavía no disponible, se abandona la sesión en lugar de elegir una acción arbitraria. Atrás cierra primero la tienda y después permite salir del mundo.

## Estado de verificación

La compilación final y su prueba física aprobada se registran en `verificacion/hito-12.json`. El vendedor de la prueba abre directamente una tienda: **las conversaciones con opciones se comprobaron con el lector portable y un peer cifrado de referencia; su ventana aún no se ha observado con una misión en el teléfono**.

Se revisaron las capturas del catálogo, artículo y cierre en el Samsung SM-S731B, ARM64/API 36. El recorrido final confirmó 13 MOVE y un STOP, 26 artículos y un brazalete de madera +0 por 500 Yang; un nuevo MAIN del servidor confirmó exactamente (477418, 952779). También se comprobó navegar a otro artículo con flecha derecha y regresar con izquierda, sin mover al personaje. La interacción final se activó con un solo toque de Hablar. Un intento anterior no activó ese toque y otro falló en una lectura de diagnóstico del helper; ambas ejecuciones retiraron sus cuentas temporales antes de repetir. La compilación final pasó el recorrido, el cierre y la limpieza. x86_64 se compila y audita; no se declara probado físicamente.

## Protocolo conservado

| Mensaje | Cabecera | Uso |
|---|---|---|
| CG_ON_CLICK | `0x0A02`, 8 bytes | Interactuar con un NPC anunciado, vivo y cercano |
| GC_SCRIPT | `0x0910`, cabecera de 7 bytes | Texto y órdenes del diálogo, sin ejecutar código local |
| CG_SCRIPT_ANSWER | `0x0901`, 5 bytes | Opciones desde cero; `254` continúa |
| GC_SHOP | `0x0810` | Apertura, catálogo, actualizaciones y cierre |
| CG_SHOP / END | `0x0801`, 5 bytes | Cerrar la tienda; esta fase no ofrece compra/venta |

El servidor actual conserva **seis campos de socket en los paquetes**, aunque la mecánica de pendientes permite tres piedras. Por eso cada artículo de tienda ocupa 55 bytes; el START ordinario mide 2209. También se comprueban hasta tres pestañas de START_EX y sus actualizaciones. Los datos se aceptan de forma atómica y se rechazan longitudes, índices y cantidades incoherentes. La retirada, muerte o sustitución del NPC cierra su interacción. Las respuestas tardías y los tiempos de espera no se presentan como confirmaciones.

El catálogo español contiene 5593 identificadores con nombre, tamaño y ruta de icono, generado a partir de los prototipos y listas actuales. Un nombre dañado del TSV se omite; un objeto sin etiqueta muestra su identificador real. No se sustituyen los iconos ausentes con imágenes de otros objetos. En el vendedor observado falta un icono entre los paquetes incluidos; su casilla sigue mostrando la cantidad y permite consultar nombre/precio.

Los iconos usan un atlas reutilizable de **2 MiB** y hasta 120 entradas, evitando crear texturas nuevas al abrir repetidamente una tienda. Se reutilizan los doce PCK y las dependencias de modelos y Python de las fases anteriores. Los gestos de cámara y la preferencia de teclado estándar continúan disponibles.

## Archivos principales

| Archivo relativo al proyecto | Función |
|---|---|
| `compartido/include/m2/net/NpcInteraction.h`, `compartido/src/NpcInteraction.cpp` | Diálogo y catálogo con límites y validación |
| `compartido/src/GameClient.cpp` | Interacción, respuestas, cierre y contadores escritos al socket |
| `compartido/tests/npc_interaction_test.cpp`, `compartido/tests/game_client_test.cpp` | Casos de datos, peer cifrado, retirada del NPC y errores |
| `plataformas/android/NpcUi.inc`, `plataformas/android/GameResources.cpp` | Ruta, ventanas originales, toques, foco y navegación con flechas/Tab |
| `datos/item-labels-es.json`, `herramientas/item_catalog.py` | Nombres españoles, tamaños, iconos y procedencia |
| `herramientas/npc_live_smoke.py` | Prueba real con cuentas propias temporales y confirmación MAIN |
| `herramientas/verificar_npc_entrega.py` | Evidencia revisada y guardas de exportación |

## Compilar y repetir las comprobaciones

Desde `metin2-local`, con los SDK y dependencias de la guía principal:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py android --apk --sdk C:\Users\Usuario\AppData\Local\Android\Sdk
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py --sdk C:\Users\Usuario\AppData\Local\Android\Sdk
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise --sdk C:\Users\Usuario\AppData\Local\Android\Sdk
python -B proyecto-multiplataforma/herramientas/npc_live_smoke.py --sdk C:\Users\Usuario\AppData\Local\Android\Sdk
python -B proyecto-multiplataforma/herramientas/verificar_npc_entrega.py --capturas-revisadas
```

La prueba necesita el servidor local activo y el teléfono desbloqueado y visible. Crea dos personajes normales nuevos, coloca las ubicaciones QA antes de su primera selección y los elimina por el protocolo normal para retirar también las cachés. No selecciona personajes existentes. Los diagnósticos permanentes omiten credenciales e identidades.

La guía `entregas/hito-12/LEEME.md` enumera los cinco ZIP para reconstruir esta fase y sus hashes. Se conserva el cliente PC instalado. Siguen pendientes inventario real, compra/venta, combate, apariencia equipada, materiales y objetos completos del mapa, y la integración móvil de mascotas y demás sistemas personalizados.
