# Hito 45 — Diario de misiones en Android

Abre **Personaje → Misiones** o pulsa `F9` con un teclado. El diario muestra hasta cinco entradas por página, con las cartas, los contadores y el tiempo restante cuando el servidor los proporciona. Los marcos, botones e iconos proceden de los paquetes del juego.

**Leer carta** abre el aviso de la misión. **Detalles** consulta la información de la etapa. Son dos acciones del protocolo original. Ambas usan el diálogo existente de Android para ver páginas y responder. Si durante el diálogo llega otra carta, aparece en el diario sin cerrar el diálogo. Al finalizar una misión, el diario retira su entrada cuando el servidor lo confirma.

## Compilación y prueba

Desde `proyecto-multiplataforma`:

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/quest_journal_live_smoke.py --timeout 45
```

La prueba cifrada comprueba las tramas antiguas cuya longitud declarada sólo incluye la cabecera y las tramas con longitud completa. También comprueba las actualizaciones parciales, la retirada de cartas, los dos comandos de apertura y el borrado de la sesión.

La prueba LAN prepara un personaje temporal de nivel 40 para recibir **El vínculo de los cinco guardianes**. Abre sus detalles, comprueba el texto real y pulsa la opción **Cerrar**. Al terminar retira la cuenta, el personaje y su caché con el protocolo de borrado del juego.

La revisión táctil y visual en Samsung sigue pendiente. El diario permite leer las misiones y su progreso. El botón para ir automáticamente al objetivo y las pantallas especiales que algunas misiones abren son pasos posteriores del port.
