# Android 0.54.0 — Acceso rápido y regreso a la partida

Marca **Guardar acceso en este teléfono** e inicia sesión normalmente. Cuando el servidor confirme el inicio de sesión, Android guarda el acceso para ese servidor. En el próximo inicio puedes tocar **Entrar como [usuario]**. La opción **Olvidar** elimina el acceso guardado. El cliente guarda una cuenta a la vez y cifra la contraseña con AES-GCM y una clave de Android Keystore.

En el mundo, **Volver** abre el menú de partida y da 60 segundos para **Regresar al juego**. La sesión sigue activa y el mundo continúa durante la espera. **Salir ahora** cierra la sesión de inmediato. Cuando se agota el plazo, el cliente regresa al acceso.

## Comandos

Desde la carpeta `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
```

Para repetir la prueba de red desde la PC, ejecuta `python -B herramientas/session_live_smoke.py --lan --timeout 45`. Usa el mismo temporizador de 60 segundos y el mismo cliente de red que Android.

Para comprobar el recorrido completo con la APK instalada y el Samsung visible, usa `python -B herramientas/session_live_smoke.py --timeout 45`. La prueba usa un personaje temporal y exige un perfil sin otro acceso guardado. Comprueba el guardado, el inicio tras reiniciar, **Olvidar**, el regreso a la misma partida y la desconexión al vencer el plazo.

La prueba física sigue pendiente. La [APK vigente](entregas/Metin2-Base-Android.apk) y el [informe de verificación](verificacion/hito-54.json) corresponden a esta versión.

Compilaron ARM64 y x86_64. Pasaron 70 pruebas del núcleo y 416 de Python, con una omitida. Se verificaron la firma y 116 bibliotecas. En la PC, la prueba del reloj confirmó el límite de 60 segundos y el reinicio del plazo al volver a abrir el menú. La prueba de Java confirmó la recuperación de las credenciales y el rechazo de datos alterados, de otra cuenta o de otro servidor.

En la LAN, el cliente reanudó la misma sesión. En la segunda apertura, el servidor respondió a una consulta de inventario cerca del límite. El cliente cerró la sesión a los 60,014 segundos y pudo volver a iniciar sesión. Se retiraron la cuenta y el personaje de prueba.
