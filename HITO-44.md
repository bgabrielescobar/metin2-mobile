# Hito 44 — Ventana de personaje y atributos

En Android, toca **Personaje** junto a **Habilidades** o pulsa `C` con un teclado. La ventana muestra el retrato, el nivel, la EXP, la vida, el maná, los puntos disponibles y las estadísticas de combate. Reutiliza el marco, los retratos, las casillas y los botones del cliente original. Se cierra con la cruz, `C` o Atrás. Mientras está abierta, los toques se destinan a la ventana.

Cada «+» asigna un punto a VIT, INT, STR o DEX mediante el comando `/stat` del juego. El cliente espera tanto el aumento como el descuento del punto antes de confirmar. El servidor aplica su límite base de 250 y los totales visibles incluyen los bonos. Si se alcanza el límite, el punto no se gasta.

La dirección LAN actual del PC es `192.168.0.9`. Se actualizó la configuración del servidor, el paquete raíz de PC y el destino del APK. Para permitir el acceso desde otros dispositivos, abre `Activar LAN.cmd` como administrador en la carpeta `metin2-local`. La regla existente sigue configurada para la dirección anterior y Windows exige un token de administrador para actualizarla.

## Compilación y prueba

Desde `proyecto-multiplataforma`:

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/attributes_live_smoke.py --timeout 45
```

Pasaron 70 pruebas del núcleo, 410 pruebas Python con una omitida y la auditoría de 116 bibliotecas Android. El ensayo LAN desde el cliente compartido comprobó que VIT pasó de 249 a 250, y que INT, STR y DEX aumentaron un punto cada uno. La solicitud adicional de VIT conservó el último punto disponible. Una conexión nueva leyó los resultados guardados y la cuenta temporal se retiró por protocolo.

El APK se compiló para ARM64 y x86_64. La prueba táctil y la revisión visual requieren un Android conectado por ADB. Para ejecutarlas con el servidor LAN activo y el teléfono desbloqueado:

```powershell
python -B herramientas/android_smoke.py --serial R5CY93RPZVD --install --exercise
python -B herramientas/attributes_live_smoke.py --phone --serial R5CY93RPZVD --timeout 45
```
