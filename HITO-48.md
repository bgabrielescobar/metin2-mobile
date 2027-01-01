# Hito 48 — Ciudad 2 de Shinsoo en Android

La versión 0.48.0 incluye Jayang, la segunda ciudad de Shinsoo. Al pisar el portal de Ciudad 1, Android carga el destino y vuelve a entrar con el mismo personaje y la sesión cifrada. El portal de regreso funciona por el mismo mecanismo.

El mapa original `metin2_map_a3` tiene 16 celdas y 11 materiales de terreno. Se incorporan sus alturas, atributos de colisión, minimapas, iluminación, cielo, niebla, sombras y agua, además de 678 instancias de objetos y 389 de vegetación. Al llegar se cargan las cuatro celdas de la esquina sureste. Al moverse hacia el interior, la ventana pasa a nueve celdas.

El servidor confirmó estos dos cruces de portal.

| Origen | Posición del portal en el servidor | Llegada |
| --- | --- | --- |
| Ciudad 1 de Shinsoo | (450100, 903300) | Ciudad 2, (400200, 899500) |
| Ciudad 2 de Shinsoo | (402000, 899600) | Ciudad 1, (450300, 905000) |

Las pruebas LAN usan cuentas temporales y verifican la reconexión y las coordenadas finales. El núcleo también lee las 16 celdas del paquete original y comprueba la carga de vecinas en el punto de llegada. Falta verificar en el Samsung la pantalla de carga, la cámara y el rendimiento. La ruta automática de misiones a través del portal y los modelos de habitantes propios de Ciudad 2 quedan pendientes.

## Compilación y pruebas

Ejecuta estos comandos desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/portal_live_smoke.py --to-city2 --timeout 45
python -B herramientas/portal_live_smoke.py --timeout 45
```

Los recursos convertidos se incluyen en `dependencias`. Para regenerarlos desde los paquetes de PC, usa el lector `m2_asset_probe.exe` compilado por `build.py core` y los exportadores locales de Granny y SpeedTree.

```powershell
python -B herramientas/terrain_materials.py
python -B herramientas/skybox_assets.py
python -B herramientas/fog_assets.py
python -B herramientas/terrain_shadow_assets.py
python -B herramientas/actor_shadow_assets.py
python -B herramientas/world_objects_assets.py
python -B herramientas/collision_assets.py
python -B herramientas/tree_assets.py
python -B herramientas/water_assets.py
```

Pasaron 70 pruebas del núcleo y 410 de Python, con una omitida. Compilaron PC y Android ARM64/x86_64. Se verificaron la firma del APK y 116 bibliotecas Android. El APK conserva 1.540 recursos con los mismos bytes que la versión 0.47.0 y añade 174 entradas, además de actualizar diez manifiestos.
