# Hito 309 · Rendimiento y chat de gremio

[APK 1.0.267](entregas/Metin2-Base-Android.apk) · código 369 · ARM64 y x86_64 · [SHA-256](build/qa309/Metin2-Base-Android.apk.sha256)

**Avance estimado del 87 % (+0).** Se amplió el chat y se verificó un perfil opcional del emulador. Continúan pendientes las caídas a resolución completa y la validación en teléfono.

## Comparación en A1

Sesiones de 30 minutos con seis reanudaciones del menú en Android 34 x86_64. Se midió la tasa de dibujo del personaje en intervalos de unos 30 segundos. Cada sesión tuvo 59 intervalos de al menos 20 segundos. Esta medida no representa los FPS de pantalla ni los mínimos instantáneos.

| Sesión | Media de dibujos/s | Peor intervalo | Intervalos bajo 50 | Mediana PSS |
| --- | ---: | ---: | ---: | ---: |
| [1.0.266, 1080 × 2280](build/qa308/emu266b-world.jsonl) | 55,45 | 10,35 | 5 | 210,4 MiB |
| [1.0.267, 1080 × 2280](build/qa309/emu267-world.jsonl) | 53,63 | 24,33 | 13 | 207,6 MiB |
| [1.0.267, 720 × 1520](build/qa309/balanced3-world.jsonl) | 59,27 | 57,98 | 0 | 207,3 MiB |

El cliente [ajusta las sombras](compartido/include/m2/world/ShadowCadence.h) cuando se acumulan cuadros lentos. Permite reutilizar la última sombra un cuadro si se mantiene la posición y desactiva la lectura de diagnóstico de la GPU durante la sobrecarga. Actualiza al desplazarse, atacar o usar habilidades. Al recuperar el ritmo vuelve a dibujar cada cuadro.

A resolución completa mejoró el peor intervalo, pero bajó la media y aumentaron los intervalos lentos. La sesión reducida terminó sin intervalos entre cuadros superiores a 100 ms. La resolución, la carga del equipo y el momento de ejecución cambiaron entre pruebas. No se puede aislar el efecto de las sombras ni garantizar el mismo rendimiento en otros equipos.

El [primer intento reducido](build/qa309/balanced.json) se desconectó tras 1284 segundos. El [registro](build/qa309/paused-frames.log) muestra una pausa de 15,3 segundos. En el segundo intento se interrumpió el entorno de pruebas y se recuperó la cuenta temporal antes de repetir. El [resumen](build/qa309/performance.json) incluye los intentos fallidos. El [cierre](build/qa309/cleanup.log) confirmó cero cuentas, personajes e índices temporales.

## Usar el perfil opcional

El [programa de prueba](herramientas/emulator_balanced_smoke.py) permite una sesión interactiva en un emulador de 1080 × 2280 con densidad 440, la APK instalada y ANDROID_HOME configurado. Sustituye el identificador por el de tu emulador. Reduce la resolución de toda la pantalla virtual y restaura los ajustes al pulsar Intro en la terminal. No está integrado en la APK.

```powershell
python herramientas/emulator_balanced_smoke.py --play --serial emulator-5584
```

## Chat de gremio

Desde el chat del mapa, escribe `/g Hola` o `%Hola`. El botón indica Gremio y los mensajes llevan la etiqueta [Gremio]. El envío exige pertenencia al gremio y conserva el límite de frecuencia del chat. No envía al mapa un mensaje de gremio rechazado.

La [prueba de dos personajes](build/qa309/guild-success.json) confirmó el canal 4 de PC, la respuesta del compañero y los rangos 15 → 14 → 15. [Captura](build/qa309/guild.png) y [cuatro pruebas nativas](build/qa309/tests.log). El primer intento de conexión del compañero falló. La repetición esperó la señal P2P del servidor aislado.
