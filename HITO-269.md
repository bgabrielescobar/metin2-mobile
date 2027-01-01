# Hito 269 · Combo montado del guerrero

[Android 1.0.228](build/qa269/1.0.228.apk) · Código 330 · [Firma](build/qa269/apk-verify.log) · [Paquete](build/qa269/package.txt) · [Avance estimado](AVANCE-PORT.md) **73 %**.

SHA-256 cc87fe3b0830d2174d7ac4292ba40cff6a9aa1627e68f0636356685522019573

## Alcance

Con un caballo de combate y una espada de una o dos manos, mantén pulsado el botón de ataque. La cadena montada termina al tercer golpe. Si mantienes el botón pulsado, puede comenzar otra cadena. El ataque a pie conserva cuatro golpes. Los caballos iniciales 20101 a 20103 siguen sin atacar.

Se integraron 12 movimientos y 12 pistas de manos de las dos variantes del guerrero. La duración procede de GR2 y las ventanas de entrada e impacto proceden de MSA. Los otros estilos montados siguen pendientes.

## Resultados

- [470 pruebas de regresión](build/qa269/regression.log) y [cuatro pruebas nativas](build/qa269/native.log) aprobadas.
- [Dos jugadores](build/qa269/pair4.json) con caballo 20104 y equipo 15 y 11205. Android x86_64 mostró las tres fases del [jinete remoto](build/qa269/party-mounted-remote.png) y del [jugador local](build/qa269/party-mounted-local.png). La pulsación de 1.450 ms produjo tres movimientos, equipo sincronizado y cero cancelaciones. Una pulsación anterior de 2.050 ms inició la siguiente cadena.
- [Prueba con enemigo](build/qa269/enemy.json) con pulsación sostenida de cinco segundos. Se enviaron nueve movimientos y cinco ataques. El servidor confirmó un paquete de daño al objetivo seleccionado. La [captura](build/qa269/party-mounted-enemy.png) muestra su derrota. Esta prueba no acredita un paquete por cada golpe.
- Quedan por probar en vivo la otra variante del guerrero, la espada de dos manos y un teléfono ARM64 físico. Las cuentas temporales se retiraron.

## Base de datos

Al iniciar desde D, Docker creó un volumen metin2-local_database-data nuevo. Las carpetas de inicialización aparecieron vacías dentro del contenedor y faltaba la tabla player.player. Los dos contextos de Docker consultados apuntaban al mismo motor. No se localizó el volumen anterior. El servidor habitual sigue pendiente de recuperación.

Las sesiones usaron el proyecto Docker aislado m2qa269 en RAM con esquema y catálogos del respaldo de 15 de noviembre de 2026. Se verificaron cero usuarios y cero personajes antes de las pruebas. No se restauraron partidas en la base persistente.
