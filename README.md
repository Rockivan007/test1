# Sunbird CamQuality Probe — Linux x86_64

**Estado: diagnóstico nativo. Todavía no fuerza 1080p60.**

Este plugin inspecciona el índice interno de Phoenix para localizar funciones relacionadas con captura/codificación de webcam. No cambia la cámara ni instala hooks.

## Instalación

1. En Sunbird abre **Settings → Sunbird → Plugins**.
2. Pulsa **+ URL** e instala:
   `https://raw.githubusercontent.com/Rockivan007/test1/main/camquality-probe.js`
3. Acepta el permiso **native** cuando Sunbird lo solicite.
4. Abre DevTools con **Ctrl+Shift+X** y consulta **Console**. Deben aparecer mensajes que empiezan por `CamQuality Probe:`.

La URL de la biblioteca y su SHA-256 ya vienen configurados por defecto; no necesitas rellenarlos manualmente.

## Biblioteca publicada

- URL: https://github.com/Rockivan007/test1/releases/download/camprobe-latest/libsunbird_camprobe.so
- SHA-256: `199c68b2f36899449153064b7fbeb74f28d0fa6f471f633200ecef7b2724d481`

## Compilación

`build.sh` compila el escáner para Linux x86_64. GitHub Actions publica el binario como asset de la release `camprobe-latest`.

**Aviso:** el permiso `native` permite ejecutar código dentro del proceso Sunbird. Revisa el código antes de aceptarlo.
