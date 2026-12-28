// @description Inspects Discord Phoenix camera/video functions for a Sunbird 1080p60 override
// @version 0.1.0
// @author OpenAI
// @platform linux-x86_64
// @permissions native

let libraryId = null;
let loading = false;

async function maybeStartProbe() {
  const url = settings.libraryUrl.trim();
  const sha256 = settings.librarySha256.trim().toLowerCase();
  if (!url || !sha256 || libraryId !== null || loading) return;

  if (!url.startsWith("https://")) {
    phoenix.log.error("CamQuality Probe: la URL de la biblioteca debe usar HTTPS.");
    return;
  }
  if (!/^[0-9a-f]{64}$/.test(sha256)) {
    phoenix.log.error("CamQuality Probe: el SHA-256 debe contener exactamente 64 caracteres hexadecimales.");
    return;
  }
  if (!phoenix.native?.load || !phoenix.native?.call) {
    phoenix.log.error("CamQuality Probe: API nativa no disponible. Usa Sunbird Desktop y acepta el permiso native.");
    return;
  }

  loading = true;
  try {
    libraryId = await phoenix.native.load(url, sha256);
    const result = phoenix.native.call(libraryId, "status");
    phoenix.log.info(`CamQuality Probe: biblioteca nativa cargada (${libraryId}); ${result || "escaneo iniciado"}`);
    phoenix.ui?.toast?.("CamQuality Probe: escaneo iniciado. Revisa los logs de Sunbird.");
  } catch (error) {
    phoenix.log.error(`CamQuality Probe: no se pudo cargar la biblioteca nativa: ${String(error)}`);
  } finally {
    loading = false;
  }
}

const settings = phoenix.settings.define({
  libraryUrl: {
    type: "text",
    title: "URL HTTPS de libsunbird_camprobe.so",
    description: "URL directa del asset de GitHub Release: https://github.com/Rockivan007/test1/releases/download/camprobe-latest/libsunbird_camprobe.so",
    default: "https://github.com/Rockivan007/test1/releases/download/camprobe-latest/libsunbird_camprobe.so",
    onChange() { void maybeStartProbe(); },
  },
  librarySha256: {
    type: "text",
    title: "SHA-256 de la biblioteca",
    description: "Pega el SHA-256 que imprime el workflow de GitHub Actions.",
    default: "",
    onChange() { void maybeStartProbe(); },
  },
});

void maybeStartProbe();
phoenix.onUnload(() => {
  libraryId = null;
});
