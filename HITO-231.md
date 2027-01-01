# Hito 231 · Flecha venenosa del Ninja

Android 1.0.191 añade Flecha venenosa (50) a la doctrina de arco. La preparación sigue la mano izquierda y el disparo sale de la derecha. El cliente muestra la trayectoria y el impacto para el Ninja local y para otros jugadores.

## Mecánica

El lanzamiento necesita arco, flechas y un objetivo. Tiene 2500 unidades de alcance base, consume 40 + 160 × potencia de habilidad y tarda 25 segundos en recargar antes de aplicar los ajustes de velocidad. El servidor resuelve el área, el daño, el derribo y la posibilidad de envenenar. Android envía un único disparo tras observar el consumo de maná y volver a validar el objetivo.

## Recursos de PC

Los ocho archivos dokgigung.msa y sus variantes determinan los tiempos en segundos. Las columnas corresponden a los cuatro grados.

| Modelo | Base | Segundo | Tercero | Cuarto |
|---|---:|---:|---:|---:|
| pc | 1,372263 | 1,304136 | 1,411192 | 1,304136 |
| pc2 | 1,236010 | 1,240876 | 1,318735 | 1,279805 |

La conversión de la preparación usa 3, 4, 4 y 6 capas por grado, cinco texturas DDS y las poses de equip_left. Las posiciones de equip_right se muestrean en el instante de disparo de cada grado. Las variantes beam de Nube tóxica aportan el vuelo y el impacto. En el modelo pc falta el archivo de audio dokgigung.mss para el grado básico en los recursos originales. Los otros siete guiones están disponibles.

## Verificación

- La prueba nativa m2_offensive_client_test.exe --poison-arrow comprueba los ocho tiempos, el apuntado remoto anticipado, la interrupción, la pérdida de alcance y el lanzamiento mediante un servidor local simulado. La opción --arrow-shower cubre la habilidad anterior.
- En herramientas, python -m unittest tests_poison_arrow tests_arrow_impact comprueba las pistas de partículas y las texturas. Se comprobó además la lectura de las ocho pistas y las cinco texturas con los decodificadores nativos.
- Falta comparar el resultado en teléfono con el servidor real, incluyendo el consumo de munición y los efectos en enemigos próximos.
