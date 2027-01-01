# Hito 299 · Nombres de objetos del cliente de PC

[APK 1.0.256, código 358](build/qa299/Metin2-Base-Android.apk) · [Firma v2 y v3](build/qa299/apk-verify.log) · [SHA-256 instalado](build/qa299/installed.sha256)

El [generador](herramientas/item_catalog.py) recuperó 380 nombres de itemdesc.txt en español por identificador exacto. Conserva los nombres existentes y descarta textos vacíos, dañados, contradictorios o demasiado largos. La fuente de PC es opcional y su huella se registra cuando está presente.

La comparación con 1.0.255 confirmó que las únicas modificaciones en los 5.593 registros son esos 380 nombres. Quedan 70 referencias numéricas, 67 con nombre vacío y tres sin entrada en el archivo español.

Se compiló para ARM64 y x86-64. En el emulador de 1 GB se actualizó desde 1.0.255 y se comprobó el arranque en frío. La huella de la APK instalada coincide con la entrega. El informe del mundo confirma que Android cargó el catálogo completo con la misma huella que el archivo empaquetado.

[Resumen e identificadores pendientes](build/qa299/summary.json) · [Verificación](build/qa299/check.py) · [537 pruebas aprobadas](build/qa299/regression.log)

[Avance estimado](AVANCE-PORT.md) **85 %** (+0). Este ciclo cubrió la instalación y la carga de recursos. Las sesiones de taller con servidor corresponden al [hito 298](HITO-298.md). Pendiente la comparación en Samsung y PC.
