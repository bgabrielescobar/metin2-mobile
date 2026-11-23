# Modelos originales de actores — hito 10

Este conversor exporta un catálogo separado del de jugadores: vendedora (`goods`), vendedor de armas (`arms`), vendedor de armaduras (`defence`), lobo (`wolf`) y perro salvaje (`stray_dog`). Los vnum se obtienen de `root/npclist.txt` y siguen la resolución original de primera declaración por vnum. Incluyen aliases de vendedores premium y mascotas que ya utilizan esos mismos modelos; no se cambian sus reglas del servidor.

Los tres comerciantes solo tienen WAIT en sus listas originales. Se exporta `idle` para ellos, sin inventar caminar o correr. Lobo y perro tienen sus WAIT/WALK/RUN originales: nueve clips en total. No se incluyen ataques, muerte, efectos, cambios de color ni apariencia equipada en este catálogo inicial.

La conversión usa el ejecutable del SDK Windows ya preparado en `build/model-export7/Release/m2_model_export.exe`, con su cuerpo y animación GR2 originales, sin cabello añadido. Para compilarlo consulta `../model_converter7/README.md`. El SDK no se ejecuta en Android.

Desde `metin2-local`:

```powershell
python -B proyecto-multiplataforma/herramientas/actor_converter10/export_actors.py
python -B proyecto-multiplataforma/herramientas/export_actor_bundle.py
```

La salida está en `build/actor-assets-hito10`. `--output RUTA` y `--exporter RUTA` permiten ubicaciones distintas. Los GR2, MSM, MSA, listas y texturas se leen sin alterarlos. Cada metadata registra sus fuentes, texturas, duración MSA, duración SDK y topología; el manifiesto registra hashes del SDK, conversor, wrapper y ejecutable.

El formato externo es `m2actors-v1`; cada clip sigue M2MODEL v1. Hay un manifiesto más nueve pares modelo/metadata: 19 archivos. El manifiesto contiene `models` con `key`, `category`, `pack`, `races`, `animations`, `textures` y `source_inputs`. Las rutas de clips son `{key}/{idle|walk|run}.m2model`. Los actores que comparten vnum/modelo deben compartir sus buffers y texturas GPU.

`../actor_models.py` valida SHA256, aliases únicos, rutas, identidad, topología y un presupuesto total de 64 MiB para los archivos exportados. `actor_root()` busca primero la exportación local y después `dependencias/actores-android`. `package_actors()` escribe `assets/actors/` en el APK. El lector de texturas debe permitir explícitamente `NPC.pck`/`Monster.pck` y `ymir work/npc/`/`ymir work/monster/`; no se amplían permisos a rutas arbitrarias.

El ZIP separado contiene las rutas `proyecto-multiplataforma/dependencias/actores-android/` y un manifiesto SHA256 independiente. Se extrae junto a los ZIP de fuentes, recursos, jugadores y CPython. Los NPC y enemigos se dibujarán únicamente si el servidor anuncia sus actores reales; este exportador no crea personajes, regens o entidades ficticias.
