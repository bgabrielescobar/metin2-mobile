# Hito 304 · Elixires automáticos y Torre Demoníaca

[APK 1.0.263, código 365](build/qa304/Metin2-Base-Android.apk) · [Firma](build/qa304/apk-verify.log) · [Huella SHA-256](entregas/Metin2-Base-Android.apk.sha256)

## Inventario

El filtro de consumibles reconoce las doce variantes de elixires automáticos compartidas por el catálogo local y el cliente de PC. El inventario muestra la carga restante y el estado. El botón ofrece activar o desactivar la recuperación y pide confirmación. La operación solo se considera confirmada cuando cambia el estado del objeto en la misma casilla y se conservan su identidad, cantidad y capacidad. Un gasto de carga por sí solo no confirma el cambio.

Se contrastaron los identificadores con `constinfo.py` y los tres valores de estado, uso y capacidad con `uitooltip.py`. Las pruebas nativas cubren 72723 a 72730, 76004, 76005, 76021 y 76022. El emulador probó directamente dos variantes con los valores de carga del respaldo y sin efectos activos al inicio.

| Objeto | Resultado en Android |
| --- | --- |
| [Sol 72726](build/qa304/elixir1/item-72726-1.png) | Activación y desactivación confirmadas, una unidad conservada. |
| [Luna 72730](build/qa304/elixir1/item-72730-1.png) | Activación y desactivación confirmadas, una unidad conservada. |

[Registro de las cuatro acciones](build/qa304/elixir1/report.json) · [103 pruebas nativas](build/qa304/core-tests.log) · [549 pruebas de Python](build/qa304/regression.log)

## Torre en el emulador

En la [primera partida](build/qa304/normal1/report.json) se usó una copia temporal del guerrero mental de nivel 105, situada ante el guardián, con el equipo y las habilidades del respaldo. Se activaron los dos elixires desde el inventario. La piedra empezó al 100 %. Se registraron 253 ataques y 253 paquetes de daño antes del ascenso al [segundo piso](build/qa304/normal1/tower-second.png). El último registro de esa sala mostró 56 bajas antes de que fallara un gesto automatizado. No se alteraron los enemigos, las llaves ni las reglas de combate.

Tras ajustar la recuperación ante un gesto interrumpido, la [segunda partida](build/qa304/normal2/report.json) terminó en el primer piso al alcanzar el límite de cuatro resurrecciones definido por la prueba. Falta completar el recorrido en una sesión normal.

La [prueba continua de dos horas](HITO-303.md) corresponde a la versión 1.0.262. No se ha repetido con la 1.0.263. Sigue pendiente investigar la desconexión con dos emuladores.

**Avance total estimado 85 % (+0).** Diez apartados tienen 4 puntos y quince tienen 3. Falta validación física y contraste completo con PC en los apartados pendientes.
