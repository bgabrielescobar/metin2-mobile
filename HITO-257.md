# Hito 257 · Altura de llegada en mazmorras

[APK de prueba 1.0.216, código 318](build/qa257/1.0.216.apk) · 605.5 MiB · ARM64 y x86_64. SHA-256 `8908ede74d9298d1dcf3aae7efb7f7170e3e1023312b5464b5c9de8160093cc6`. [Firma v2 y v3](build/qa257/apk-verify.log) y [verificación de 8026 archivos y bibliotecas](build/qa257/package.txt).

**[Avance global estimado del 64 %](AVANCE-PORT.md)**. La corrección mejora dos áreas que ya tenían 3 de 4 puntos. Siguen pendientes el contraste completo con PC y las pruebas físicas. Se usó el emulador de Android 14 x86_64 a 800 × 450 con el servidor local.

## Comparación visual

- **Skipia, portal 10080**. [Antes](build/qa256/phone/route-72-10080.png) y [después](build/qa257/final/route-72-10080.png). El piso está 212 cm por encima del terreno. [Al publicar el mapa](plataformas/android/GameResources.cpp), el personaje se coloca sobre la superficie de los objetos estáticos antes del primer fotograma, igual que durante la marcha.
- **Mazmorra de arañas, portal 10016**. [Antes](build/qa256/phone/warp-10016.png), [primer ajuste](build/qa257/phone/warp-10016.png) y [resultado](build/qa257/final/warp-10016.png). El plano negro atravesaba el piso y las escaleras. [La copia de los vértices para la GPU](plataformas/android/TerrainView.cpp) baja 32 cm únicamente en el mapa 104. La geometría de los escalones, la altura de paso y los datos de colisión no cambian. La separación es un ajuste visual específico para este mapa.
- **Regreso a Skipia, portal 10079**. En la [primera planta](build/qa257/final/route-73-10079.png) se debe revisar la zona negra a la derecha. Se verificó la posición de llegada, queda por comprobar la visibilidad al girar la cámara y durante el recorrido.

## Ensayo de la versión entregada

Las seis transferencias se iniciaron con personajes temporales en los portales. Se comprobó el mapa, la posición, la carga de los objetos, el dibujo del personaje y la altura del piso frente a la lectura nativa. La tolerancia de altura fue de 0,2 cm. Se verificó la retirada de cada cuenta temporal y del acceso de prueba de Android. [Comparación numérica](build/qa257/arrivals.json).

| Portal | Mapas | Terreno (cm) | Piso esperado (cm) | Android (cm) | Evidencia |
| --- | --- | ---: | ---: | ---: | --- |
| 10080 | 72 → 73 | 16383.5 | 16595.5 | 16595.5 | [Captura](build/qa257/final/route-72-10080.png) |
| 10016 | 63 → 104 | 16512.5 | 16512.5 | 16512.5 | [Captura](build/qa257/final/warp-10016.png) |
| 10079 | 73 → 72 | 16489.5 | 16499.3 | 16499.3 | [Captura](build/qa257/final/route-73-10079.png) |
| 10098 | 71 → 217 | 16383.5 | 16529.3 | 16529.3 | [Captura](build/qa257/final/route-71-10098.png) |
| 10097 | 217 → 71 | 16307.0 | 16405.0 | 16405.0 | [Captura](build/qa257/final/route-217-10097.png) |
| 10015 | 104 → 63 | 19186.5 | 19186.5 | 19186.5 | [Captura](build/qa257/final/warp-10015.png) |

La primera tanda, con una compilación provisional, tuvo un intento sin confirmación de creación de personaje. Se comprobó la limpieza. La tanda completa pasó con el APK final. Las pruebas cubren las transferencias automáticas y el primer encuadre. Faltan recorridos a pie y validación en ARM64 físico.

[457 pruebas automáticas](build/qa257/tests.log) y [811 celdas de 66 mapas](build/qa257/verification.json). El [lector nativo](compartido/tests/region_probe.cpp) calcula ahora la altura de llegada de los puntos de las regiones convertidas. [La prueba de Android](herramientas/portal_live_smoke.py) compara la altura contra los valores de [check_regions.py](herramientas/check_regions.py). Los 57 cruces del servidor del [hito anterior](HITO-256.md) son evidencia de esa versión. Los tres destinos sin registrar siguen pendientes.

Para reproducir las seis pruebas con el servidor local ya iniciado, los recursos generados, la APK instalada y una carpeta de resultados nueva, ejecutar desde la raíz del proyecto.

```powershell
cmake --build build/windows --config Release --target m2_region_probe
python herramientas/check_regions.py
python herramientas/portal_matrix.py --output build/revision257 --serial emulator-5584 --route route-72-10080 --route warp-10016 --route route-73-10079 --route route-71-10098 --route route-217-10097 --route warp-10015
```
