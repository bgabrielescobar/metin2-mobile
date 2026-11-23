# Conversor de armaduras

Herramienta Windows fuera del cliente. Parte del conversor de armas del hito 15,
con `--body armor.gr2` para enlazar una malla de armadura al esqueleto base
original. El cabello se conserva como otra malla enlazada. No se modifican los
conversores ni las dependencias históricas.

`armor_assets.py` lee `VALUE3` del prototipo de armaduras y `ShapeIndex`,
`Model`, `SpecialPath`, `SourceSkin/TargetSkin` y sus variantes numeradas del
MSM. Cada geometría se convierte una vez con los clips generales idle/walk/run;
los cambios de color se resuelven mediante materiales en el manifiesto, sin
duplicar las poses. Las texturas conservan exactamente los bytes originales.

También se exporta la clasificación de opacidad de `CGrannyMaterial::Create`:
un mapa de opacidad o material Blend marca el recorte; los demás materiales
son opacos. El alfa del difuso puede contener brillo y no debe recortar la
armadura. Esta clasificación se conserva por rango de material y tras recrear
el contexto gráfico.

El SDK Granny ya proporcionado solo se utiliza en este paso offline; Android
carga M2MODEL mediante el lector portable existente. Las animaciones utilizan
el esqueleto base y el mismo tiempo de muestreo que las trayectorias de armas.
Para reconstruir el APK desde la entrega basta la dependencia exportada y las
demás dependencias; no hace falta regenerar GR2.
