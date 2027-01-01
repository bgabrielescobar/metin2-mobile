# Android 0.56.0 — Bokjung y Bakra

Android incorpora Bokjung, Ciudad 2 de Chunjo, y Bakra, Ciudad 2 de Jinno. Ambas usan los paquetes de PC con 16 celdas por mapa. La carga incluye alturas, minimapa, colisiones, materiales, cielo, niebla, iluminación, sombras, agua, edificios y árboles. Bokjung incluye 547 instancias de objetos y 431 de vegetación. Bakra incluye 281 instancias de objetos y 291 de vegetación.

Los portales usan el mismo personaje y una conexión cifrada al canal de destino. Si el personaje quedó guardado en un mapa servido por otro proceso, su selección abre el puerto anunciado por el servidor. El cliente valida que el puerto esté configurado y que pertenezca al mismo servidor. Al recibir la posición, Android carga la escena antes de entrar al mundo.

| Portal | Llegada | Puerto de destino |
| --- | --- | --- |
| Chunjo → Bokjung | (111800, 216100) | 11011 |
| Bokjung → Chunjo | (87600, 213100) | 11012 |
| Jinno → Bakra | (906400, 221400) | 11011 |
| Bakra → Jinno | (937200, 218800) | 11013 |

Las ciudades reutilizan los modelos de actores ya portados que coinciden con los identificadores del servidor. La búsqueda automática de misiones a través de portales sigue disponible para Shinsoo y Jayang. La revisión visual y táctil de Bokjung y Bakra en el Samsung queda pendiente.

## Compilación y pruebas

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/portal_live_smoke.py --portal chunjo-city2 --timeout 45
python -B herramientas/portal_live_smoke.py --portal chunjo-return --timeout 45
python -B herramientas/portal_live_smoke.py --portal jinno-city2 --timeout 45
python -B herramientas/portal_live_smoke.py --portal jinno-return --timeout 45
```

Los informes LAN quedan en `build/hito56-*.json`. Cada prueba usa un personaje temporal. El APK vigente está en `entregas/Metin2-Base-Android.apk`.

## Verificación

Se recorrieron los cuatro portales en la LAN con el cliente compartido de Windows. En cada caso, una nueva conexión confirmó que el servidor guardó la posición de llegada. Se retiraron las cuatro cuentas y sus personajes. También pasó la regresión de Shinsoo. El portal de Jayang entregó los 78 puntos de pesca hasta el NPC.

Pasaron las 70 pruebas del núcleo y 416 pruebas de Python, con una omitida. Compilaron PC, ARM64 y x86_64. El APK firmado contiene 116 bibliotecas Android verificadas y 2.177 entradas de recursos. [Informe de verificación](verificacion/hito-56.json).
