# Hito 302 · Ataque libre y especialistas de la Torre

[APK 1.0.259, código 361](build/qa302/Metin2-Base-Android.apk) · [Firma](build/qa302/apk-verify.log) · [Huella instalada](build/qa302/installed.sha256) · [Resumen](build/qa302/summary.json)

## Ataque libre en Android

Con el giro asistido activo, el primer contacto válido del ataque libre solicita la selección del enemigo alcanzado. Se respeta la selección manual y cualquier solicitud pendiente. El cliente mantiene el alcance, el barrido y las reglas de daño del servidor. Si la solicitud de selección está limitada, el ataque válido sigue su curso.

La prueba en el emulador de 1 GB usó los botones Acercarse y Mirar para orientar al personaje y cerró la selección antes de atacar. La prueba mantuvo la palanca pulsada con el primer dedo durante el combo. Se registraron tres ataques, una nueva selección confirmada con HP y dos paquetes de daño. Se verificó la reentrada y el movimiento simultáneo con la cámara.

[Combate](build/qa302/free/npc-touch-combate.png) · [Reentrada](build/qa302/free/npc-touch-reentrada.png) · [Cámara](build/qa302/free/npc-touch-mover.png) · [Informe](build/qa302/free/resultado-world-live-android.json)

## Torre en Android 1.0.258

El ensayo anterior recibió al herrero común. Esta vez se usó el mapa temporal de QA274 con los tres especialistas. Se comprobaron la cancelación, la mejora por 600 Yang, el saldo final de 99 400 Yang y el consumo de la recompensa después de reconectar. El mapa normal sigue sin cambios. Falta comprobar el recorrido completo hasta los especialistas en una partida normal.

| Especialista | Mejora | Resultado |
| --- | --- | --- |
| Armero 20074 | 10 → 11 | [Verificación](build/qa302/weapon/resultado-world-live-android.json) |
| Armaduras 20075 | 11200 → 11201 | [Verificación](build/qa302/armor/resultado-world-live-android.json) |
| Joyero 20076 | 14000 → 14001 | [Verificación](build/qa302/jewel/resultado-world-live-android.json) |

El joyero completó 20 ciclos en 184,4 segundos. Las [seis muestras](build/qa302/jewel/workshop-stability.json) registraron entre 200 y 210 MiB de PSS. Este intervalo no acredita estabilidad durante horas.

[543 pruebas de herramientas](build/qa302/regression.log) · [Combo nativo](build/qa302/ctest.log) · [Seis pruebas nativas adicionales](build/qa302/core-tests.log) · [Comprobador](build/qa302/check.py) · [Cierre del servidor](build/qa302/cleanup.log)

[Avance estimado](AVANCE-PORT.md) **85 %** (+0). Queda pendiente la validación física y la comparación del alcance principal con PC.
