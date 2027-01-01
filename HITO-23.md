# Hito 23 — Giro de espada, Android 0.23.0

Instalado y probado en el Samsung SM-S731B con Android 16/API 36. Giro de espada confirmó entrenamiento normal, acercamiento, animación original con arma sincronizada, maná recibido, daño real, bloqueo durante la recarga y aprendizaje conservado en una conexión nueva. Pasaron 40 contratos CTest, 130 comprobaciones Python, cinco contratos nativos en el teléfono y las auditorías del APK. PC y Android ARM64/x86_64 compilan. La prueba final y sus nueve capturas se registran en `verificacion/hito-23.json`; la entrega queda en `entregas/hito-23/`.

## Comportamiento

Giro de espada es la primera habilidad ofensiva de esta fase, para guerreros de doctrina corporal con espada de una mano. Se aprende con un punto desde la tercera fila de «Habilidades». La doctrina se sigue eligiendo mediante el flujo original del maestro en PC.

El tercer botón táctil usa el icono original `palbang_01.sub`. También puede usarse con 3 o L2. Conserva su dedo independiente de la palanca y la cámara. La ventana de habilidades tiene tres filas y navegación de teclado/mando adaptada a la cantidad de habilidades disponibles. Aura, Berserk y Cuerpo fuerte permanecen en la base.

Al pulsar Giro, el cliente utiliza el enemigo seleccionado o pide un objetivo cercano. Espera la confirmación de su barra de vida y, si hace falta, se acerca mediante la navegación y las colisiones del terreno. Una pulsación inicia un lanzamiento; no se repite automáticamente.

Esta fase reproduce el evento circular `Event02` de la animación original `palbang.msa`:

| Regla | Valor |
|---|---:|
| Inicio del evento | 0,992701 s |
| Ventana de impacto | 0,200000 s |
| Radio de la esfera | 200 unidades |
| Enemigos distintos por lanzamiento | Hasta 12 |
| Duración de la animación | 2 s |
| Maná en habilidad nivel 1 | 56 |
| Recarga con velocidad de hechizo 100 | 15 s + margen local de 250 ms |

El límite efectivo de 12 procede de `skill_proto`; la animación original admite 18 contactos. El servidor actual no marca esta habilidad como `SPLASH`: el cliente solicita un impacto de tipo 2 para cada enemigo válido del círculo. No convierte esos impactos en ataques básicos ni solicita daño para NPC, jugadores, metines tipo 2, identidades desconocidas, enemigos muertos o fuera del radio.

Se espera una disminución de maná recibida antes de solicitar impactos. Tanto el reloj real como el avance de la animación deben estar dentro de la ventana original. Cada enemigo solo puede recibir una petición por lanzamiento. Si se pierde la ventana por una pausa o retraso, no se envían golpes tardíos. Al interrumpir la acción se conservan recuperación y recarga.

El daño no se calcula ni se resta de la vida en el cliente. `GC_DAMAGE_INFO` y la barra de objetivo siguen siendo datos recibidos. El servidor utiliza `DAMAGE_NORMAL` tanto para ataques básicos como para daño de habilidades; esa marca no distingue el tipo de golpe. Ese paquete tampoco identifica al atacante: el diagnóstico registra daño observado cerca del lanzamiento, no una confirmación inequívoca de cada petición. La ejecución final observó daño real sin enviar ataques básicos durante Giro y completó salida, reentrada y limpieza en una misma ejecución. Envió doce solicitudes a enemigos distintos y recibió un evento de daño positivo; esto no certifica doce impactos aceptados individualmente.

## Alcance y límites

Se exportaron cuerpo y seguimiento del arma originales para guerrero masculino y femenino. Las 28 apariencias de armadura admiten doce clips, con un máximo de 39.352.992 bytes de poses dentro del límite de 67.108.864 bytes. No se aumentó el máximo de doce animaciones ni el presupuesto de memoria.

Se reproduce el evento esférico de la animación base. Quedan pendientes el barrido del arma, los efectos MSE, el empuje visual del cliente, otros ataques, otras clases/armas y el resto del mundo. Esta fase conserva al personaje en su posición al lanzar; no añade desplazamiento automático de raíz. La comprobación física cubrió un guerrero masculino y enemigos ordinarios soportados por el catálogo actual. La variante femenina y las demás apariencias pasaron la validación de modelos, sin afirmar observación física.

Los frontends PC y Android continúan separados sobre componentes compartidos. Compilar PC no implica que la interfaz nueva de Android esté sustituida en el cliente PC instalado.

## Validación completada

- 40 contratos CTest: uso original de habilidad, golpes de tipo 2, orden de maná, ventana temporal, radio, doce enemigos únicos, duplicados, enemigos inválidos, recarga, cancelación, muerte, reinicio de sesión y tercera captura táctil.
- 130 comprobaciones Python, incluidas reglas públicas, archivos alterados, rutas inseguras y piezas de animación incompletas.
- 14 fuentes de Giro comparadas con los PCK originales; dos clips con sus seguimientos de arma y reglas públicas comparados con el APK.
- Regresión de las habilidades personales y de los combos; cliente PC completo y adaptador de paquetes compilados.
- Android ARM64/x86_64 y auditoría de 116 bibliotecas ELF: dependencias completas, alineación de 16 KiB y bytes del APK coincidentes.

La prueba LAN final del 3 de noviembre de 2026 pasó con el APK SHA-256 `d6f798f7a67c9d889e609abb8570a08a6ae0cf9f94047be22349630d206eb260` (322.815.077 bytes): un lanzamiento, un acercamiento, doce solicitudes de impacto de tipo 2, un evento de daño positivo observado, objetivo de 100 % a 0 % de vida y 236 dibujados con cuerpo/arma sincronizados. No hubo ataques básicos ni repeticiones durante la recarga. La nueva conexión conservó Giro en nivel 1 y tres puntos disponibles. Aura/Berserk repitieron sus aumentos reales de ataque 22→28 y velocidad de ataque 142→144; sus niveles persistieron y Berserk seguía activo. Aura terminó al salir por la retirada original del arma. Cuerpo fuerte conserva su comprobación física del Hito 22 y los contratos compartidos de esta fase.

Los dos personajes temporales se eliminaron por el protocolo normal antes de retirar cuentas, índices y cachés; también se retiró la puerta temporal de QA. Después pasaron los cinco contratos ARM64 de Giro, habilidades personales, controles táctiles y combos, con ejecutables temporales retirados y estado de la app vacío tras salir. Se revisaron las nueve capturas de la ejecución final.

Se corrigieron dos fallos del comprobador: cerrar una barra de objetivo ya retirada tras la muerte y pulsar un rectángulo diminuto de un enemigo móvil. La prueba de enemigos usa el selector táctil fijo del juego y exige respuesta de objetivo/vida recibida del servidor; no lo registra como selección por ray picking. `verificacion/hito-23-compilacion.json` y el registro de preparación anterior conservan el estado previo; `verificacion/hito-23.json` certifica la ejecución final.

Docker Desktop y el contenedor existente de MariaDB se iniciaron durante la preparación. En la ejecución final los servicios de juego estaban detenidos: se iniciaron con `python -B manage-local.py start`, tras comprobar que los ejecutables instalados eran idénticos a los de `server/share/bin`. No se desplegó una compilación nueva ni se cambiaron el balance o jugadores existentes. La cuenta del intento sin servicios se retiró mediante la recuperación con comprobaciones de propiedad antes de repetir la prueba.

## Archivos principales

- `compartido/include/m2/net/OffensiveSkill.h`: reglas de Giro y diagnóstico.
- `compartido/src/OffensiveSkillClient.inc`: uso, impactos, límites y cancelación.
- `plataformas/android/OffensiveUi.inc`: selección, acercamiento y lanzamiento.
- `plataformas/android/SkillUi.inc`: tercera fila y accesos originales.
- `herramientas/offensive_assets.py` y `dependencias/giros-android/`: recursos y reglas públicas.
- `compartido/tests/offensive_client_test.cpp`: peer cifrado y casos negativos.
- `herramientas/offensive_live_smoke.py`: prueba LAN con personajes propios de nivel 5 creados exclusivamente para QA.

## Comandos

Desde esta carpeta:

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_giro.py
python -B herramientas/verificar_recursos_habilidades.py
python -B herramientas/verificar_recursos_combo.py
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_hito23.py --solo-compilacion
```

Con el Samsung conectado, autorizado y desbloqueado:

```powershell
python -B herramientas/android_smoke.py --install --exercise
python -B herramientas/offensive_live_smoke.py
python -B herramientas/offensive_native_smoke.py
```

La prueba usa cuentas nuevas propias. Prepara nivel, doctrina y puntos antes de la primera selección, con guardas de identidad completas; aprende la habilidad mediante `/skillup` desde la UI. No escribe habilidades en el blob, privilegios GM ni objetos arbitrarios. Utiliza el cofre normal de aprendiz para equipar espada y armadura +5. Confirma aprendizaje persistido en una nueva conexión y elimina personajes/cachés por el protocolo normal antes de limpiar cuenta e índice.

Si esa prueba se interrumpe:

```powershell
python -B herramientas/offensive_live_smoke.py --recover build/resultado-world-live-android.json
```

Después de comprobar el resultado y revisar las nueve capturas:

```powershell
python -B herramientas/verificar_hito23.py --capturas-revisadas
python -B herramientas/entregar_hito23.py
```
