# Hito 25 — Pelea y visibilidad de mobs, Android 0.25.0

Instalado y probado en el Samsung SM-S731B. Se corrigieron tres diferencias del cliente Android: faltaban animaciones de combate, se ocultaba al mob al recibir DEAD y el descarte de pantalla dependía de un punto central. La base compila para PC y Android ARM64/x86_64. Pasaron 43 contratos CTest, 156 comprobaciones Python y nueve contratos nativos. La prueba LAN completó combate, reentrada y limpieza de dos personajes QA propios. Se revisaron cinco capturas.

## Cambios

Los modelos de perros y lobos pasan de reposo/caminar/correr a siete movimientos: se añaden dos variantes de ataque, reacción al golpe y muerte. Todos se exportan desde las MSA/GR2 declaradas en el `motlist.txt` original; no se inventan poses. El catálogo completo pasa de nueve a diecisiete animaciones, con cinco modelos y 35 archivos, que ocupan 9.100.808 bytes antes de comprimir, dentro del presupuesto de 64 MiB.

El cliente reproduce ataques al recibir FUNC_ATTACK/FUNC_COMBO del servidor, con su velocidad de ataque. Cada aviso tiene su propio reloj, por lo que se puede repetir un movimiento sin perder el reinicio. Las dos variantes normales se alternan en esta fase; no se pretende reproducir la misma secuencia aleatoria de selección del cliente clásico. El daño positivo recibido permite mostrar la reacción del mob sin calcular ni descontar HP en Android. La muerte tiene prioridad sobre ataque y desplazamiento.

Cuando un ataque llega hacia el mismo destino de un MOVE aún activo, se conserva el tiempo pendiente de ese desplazamiento antes de reproducir el golpe. Evita el salto inmediato a ese punto sin inventar velocidad ni destino. Las correcciones de posición sin un MOVE válido conservan el comportamiento de recepción anterior.

Al recibir DEAD se conserva el actor, se reproduce la muerte una vez y se mantiene la última pose. Solo CHARACTER_DELETE retira la identidad recibida. Los cuerpos no son objetivos seleccionables y no pueden recibir nuevas reacciones de daño/ataque. Una muerte duplicada no reinicia su animación. Cambiar/reutilizar una identidad de actor reinicia el reloj de presentación de ese cuerpo.

El descarte utiliza el volumen del modelo que engloba todos sus clips, incluyendo cuerpos parcialmente fuera de pantalla o cruzando el plano cercano. Los proxies táctiles mantienen su regla más estricta cerca de la cámara para evitar que un cuerpo intercepte toda la pantalla. Se prioriza el objetivo seleccionado y se aplica un margen de permanencia del 10 % a los cuerpos del fotograma anterior para reducir cambios constantes al llegar al límite de 96 actores dibujados. No se aumenta ese límite ni la distancia de 5500 unidades. Los descartes por pantalla y por presupuesto se registran por separado.

Las decisiones de perseguir, atacar, causar daño y reaparecer siguen perteneciendo al servidor original. No se modificó la IA del servidor, el balance, los enemigos existentes ni personajes personales. No se desplegaron binarios nuevos del servidor o del cliente PC clásico.

## Verificación

- Prueba cifrada: ADD/MOVE/ATTACK/daño positivo/DEAD repetido/DELETE y limpieza al salir, sin fabricar enemigos desconocidos ni HP.
- Prueba de movimiento: variantes, velocidad de ataque, reacción, aturdimiento, muerte sin repetición, reloj con vuelta de contador y acciones repetidas.
- Prueba de visibilidad: cuerpo parcialmente visible con el centro fuera de pantalla, cuerpo totalmente fuera y cruce del plano cercano sin crear un proxy táctil gigante.
- 57 fuentes de modelos/texturas/scripts comparadas con los PCK originales; los 17 clips se leen y sus bytes se comparan con el APK final.
- Regresión de Aura/Berserk, Giro, anillos originales y combos. 116 ELF con dependencias completas y alineación de 16 KiB.

En la prueba LAN el servidor envió un ataque de mob, se observaron 26 dibujados de su ataque y se confirmó daño al personaje: 760→755 HP en la instantánea validada. Una captura posterior muestra 750 HP por un segundo ataque natural. Se recibieron diez muertes, cuyos cuerpos siguieron dibujándose. Se aplicó una pulsación normal de ataque adicional después de Giro para provocar al grupo natural; no se crearon mobs ni se alteraron sus estadísticas. La captura de ataque muestra al enemigo junto al personaje y los cuerpos tendidos. Las dos cuentas, personajes, índices, cachés y puerta temporal de pruebas quedaron retirados.

La observación física cubre perros y un guerrero masculino; lobos y todas las nuevas animaciones pasan exportación/lectores y contratos. La geometría del borde se comprueba de forma determinista; no se afirma una prueba física exhaustiva de todos los ángulos, cantidades de mobs o mapas. El informe `verificacion/hito-25.json` vincula el APK exacto, las fuentes, los contratos y las cinco capturas revisadas.

## Alcance pendiente

Otras familias de mobs, habilidades especiales, derribos/levantarse, reacciones direccionales, empuje completo, retirada visual con fundido y el resto del mundo. El servidor puede retirar actores legítimamente al salir de su área de interés; esta fase no conserva enemigos fantasma después de DELETE. El límite de 96 cuerpos y los modelos todavía no portados también pueden limitar lo visible. Las mejoras actuales cubren el combate básico del catálogo existente, no una equivalencia completa de todo el juego PC.

## Comandos

Desde `metin2-local/proyecto-multiplataforma`:

```powershell
python -B herramientas/actor_converter10/export_actors.py --combat --output build/actor-assets-hito25
python -B herramientas/target_labels.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_mobs.py
python -B herramientas/verificar_recursos_efectos.py
python -B herramientas/verificar_recursos_giro.py
python -B herramientas/verificar_recursos_habilidades.py
python -B herramientas/verificar_recursos_combo.py
python -B herramientas/verify_python_artifacts.py
python -B herramientas/android_smoke.py --install --exercise
python -B herramientas/mob_combat_live_smoke.py
python -B herramientas/mob_combat_native_smoke.py
python -B herramientas/verificar_hito25.py --capturas-revisadas
python -B herramientas/entregar_hito25.py
```

Si una prueba deja cuentas pendientes:

```powershell
python -B herramientas/mob_combat_live_smoke.py --recover build/resultado-world-live-android.json
```

Las fuentes incluyen `dependencias/actores-combate`; la compilación las utiliza sin depender del directorio build. Para reconstruir se reutilizan las seis dependencias históricas de la entrega. SDK y compiladores se instalan aparte. Las entregas anteriores quedan en sus carpetas.
