# Sunbird CamQuality Probe — Linux x86_64

**Estado: diagnóstico nativo. Todavía no fuerza 1080p60.**

Este proyecto prepara la instrumentación para localizar funciones internas de captura/codificación de webcam en Discord Phoenix. No modifica la cámara ni instala hooks.

## Archivos
- `index.js`: plugin JavaScript de Sunbird.
- `native/camprobe.c`: escáner del índice de código Phoenix.
- `build.sh`: compilación Linux x86_64.

## Uso
1. Instala `index.js` desde Settings → Sunbird → Plugins → + File.
2. Configura la URL HTTPS y el SHA-256 de `libsunbird_camprobe.so`.
3. Acepta el permiso `native`.
4. Abre DevTools con `Ctrl+Shift+X` y busca `CamQuality Probe`.

El binario se compila y publica automáticamente como asset de GitHub Release al actualizar `main`. El flujo de GitHub Actions imprime el SHA-256 exacto.

**Aviso:** el permiso `native` permite ejecutar código dentro del proceso Sunbird. Revisa el código antes de aceptar.