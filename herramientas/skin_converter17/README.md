# Mallas ponderadas y poses de huesos compartidas

Conversor offline Windows con el SDK Granny proporcionado. Conserva los
conversores y exportaciones anteriores. Añade dos salidas al muestreo original:

- M2SKIN v1: 32 bytes de cabecera; cada vértice tiene posición/normal/UV en
  float32, cuatro pesos byte cuya suma es 255 y cuatro índices de hueso uint16.
  Sigue el flujo original de índices y rangos/materiales. Los huesos locales
  de cada malla se remapean al esqueleto base, igual que el deformador del SDK.
- M2BONES v1: 32 bytes de cabecera y matrices compuestas 4×4 en float32,
  orden cuadro/hueso. Se usa el mismo muestreo 15 FPS/duración que cuerpo/armas.
  Un hueso identidad adicional conserva mallas rígidas sin enlaces.

No se reducen muestras ni se cuantizan posiciones. Se rechazan más de cuatro
influencias y pesos no normalizados. `skinned_assets.py` comprueba que cada
geometría estática sea idéntica entre clips y que todos los modelos de una raza
produzcan exactamente el mismo archivo de poses. Contrasta también el muestreo
del SDK con la exportación anterior; hay variaciones de últimos bits por la
ruta SIMD/asignaciones del SDK, que se miden sin cambiar los originales.

El lector y reconstrucción portables están en `compartido/src/Skinning.cpp`.
Android reconstruye los clips del equipo al cargarlo, reutilizando el render
anterior. No se ejecuta el SDK ni se reconstruye geometría cada cuadro. Este
formato también puede servir a un futuro backend de skinning GPU; esa parte
todavía no está implementada.
