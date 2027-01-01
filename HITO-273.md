# Hito 273 · Taller, pergaminos y herreros especiales

[APK 1.0.232](build/qa273/1.0.232.apk) · Código 334 · [Firma](build/qa273/apk-verify.log) · [Instalación](build/qa273/package.txt) · [Avance total](AVANCE-PORT.md) **73 %**

## Cómo usarlo en Aventura → Taller

- **Fabricar**. Habla con el artesano, elige la opción de fabricación y pulsa «Solo disponibles». El filtro considera las pilas de la mochila, el saldo y el orden en que el servidor resuelve las recetas. «Ver todas» permite revisar qué falta. Pulsa «Preparar» para comprobar el coste antes de gastar materiales.
- **Herrero**. Guarda la pieza en la mochila. El Taller busca al herrero compatible más cercano a menos de 700 unidades. Reconoce el normal (20016), el especial (20091), armas (20044), armaduras (20045) y joyería (20046). El aviso genérico de pérdida del herrero aparece incluso en recetas del 100 %.
- **Pergaminos**. Puedes usarlos sin un herrero. «Cambiar pergamino» aparece cuando llevas varios. Se muestran las piezas compatibles según el tipo de pergamino, el nivel y la familia de mejora. Comprueba la casilla, el coste, la probabilidad y los materiales antes de confirmar. Si cambia la mochila, vuelve a consultar. Ante un resultado sin confirmar, revisa la mochila antes de repetir.

El catálogo se genera con `python herramientas/workshop_assets.py`. Contiene 107 recetas, 2 570 piezas y 19 objetos de mejora de seis tipos. Las probabilidades modificadas corresponden a las reglas del servidor local. Si se cambia la configuración regional o las reglas del servidor, hay que revisar esas tablas. La opción `--check` comprueba la sincronización de los archivos de datos.

## Pruebas en Android x86_64 con 1 GB

Cada prueba usó un personaje nuevo de nivel 40 con 100 000 Yang en el entorno temporal. Se comprobó la mochila y el saldo en la sesión y después de reconectar.

| Prueba | Resultado observado | Evidencia |
| --- | --- | --- |
| Fabricación en el mapa 3 | Dos pilas de 40 y 60 jugos y una Florecilla produjeron 100 Agua Bo sin coste. | [Filtro](build/qa273/multi2/party-bench-recipes.png) · [Registro](build/qa273/multi2.json) |
| Herrero 20091 | Cancelar conservó todo. El segundo intento consumió dos pergaminos y un panfleto, entregó Espada Tritón +0 y dejó 0 Yang. | [Consulta](build/qa273/special2/party-bench-quote.png) · [Registro](build/qa273/special2.json) |
| Pergamino de Bendición | El intento al 30 % falló. La espada bajó de +8 a +7. Se gastaron dos porcelanas, el pergamino y 75 000 Yang. | [Consulta](build/qa273/risk/party-bench-quote.png) · [Registro](build/qa273/risk.json) |
| Pergamino de la Guerra | Tras 62 consultas y cancelaciones, una mejora al 100 % dejó Espada +1 y 99 400 Yang. | [Consulta](build/qa273/soak/party-bench-quote.png) · [Registro](build/qa273/soak.json) |

Durante 605,3 segundos se tomaron 17 muestras. La memoria PSS osciló entre 202,8 y 214,2 MiB. El contador de dibujos del personaje avanzó de 285 a 35 613. Esta prueba no descarta fugas a largo plazo.

Para repetir en el entorno aislado m2qa269, usa `herramientas/workshop_live_smoke.py` con `--multi`, `--special`, `--risk` o `--scroll --seconds 600`. La prueba de riesgo admite éxito o descenso según el resultado del servidor. Las primeras pruebas de preparación permitieron corregir la opción del segundo artesano y separar los materiales sin apilar de la segunda casilla de la espada.

[6 pruebas nativas](build/qa273/native.log) y [470 pruebas Python](build/qa273/regression.log) superadas. La [limpieza](build/qa273/cleanup.txt) registró cero cuentas, personajes y objetos.

## Pendiente

Se compiló para ARM64 y x86_64. Faltan teléfono ARM64 físico, sesiones de varias horas, comparación con PC, herreros de la torre con requisitos de misión y validación en vivo de los especialistas de armas, armaduras y joyería y de los demás pergaminos. Inventario, oficios y rendimiento siguen en 3 de 4 puntos.

SHA-256 `2524e4785ca55fc3b8e86fbb74529bb2143d8a2faa7b798054fe8c7f48af71a1`
