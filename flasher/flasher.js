import { checkSecurity } from "./screen-security.mjs";

const flashBytes = 0x1000000;
const byId = (id) => document.getElementById(id);
const fileInput = byId("file");
const status = byId("status");
const progress = byId("progress");
const download = byId("download");
const serialSupported = window.isSecureContext && "serial" in navigator && !/Android/.test(navigator.userAgent);
let serialTools;
let md5;
let manifestPath;
let checkedPort;
let connectionGeneration = 0;
let installDialog;
let busy = false;

function validBackup(file) {
  return file && file.size === flashBytes && /\.bin$/i.test(file.name);
}

function updateControls() {
  const available = serialSupported && !busy;
  byId("install").disabled = !(available && manifestPath && checkedPort);
  byId("check").disabled = byId("backup").disabled = fileInput.disabled = !(available && serialTools);
  byId("restore").disabled = fileInput.disabled || !validBackup(fileInput.files[0]);
}

function showProgress(stage, done, total) {
  const percent = Math.floor(100 * done / total);
  if (progress.hidden || progress.value !== percent) {
    progress.hidden = false;
    progress.value = percent;
    status.textContent = stage + " " + percent + "%";
  }
}

async function backup(loader) {
  const image = new Uint8Array(flashBytes);
  // readFlash accumulates packets by copying. Bound each read and check
  // the stub's trailing MD5 frame before starting the next read.
  const chunkSize = 256 * 1024;
  for (let offset = 0; offset < flashBytes; offset += chunkSize) {
    const chunk = await loader.readFlash(offset, chunkSize, (_, count) => {
      showProgress("Reading screen", offset + count, flashBytes);
    });
    const digest = await loader.transport.read(loader.FLASH_READ_TIMEOUT);
    const expected = Array.from(digest, (byte) => byte.toString(16).padStart(2, "0")).join("");
    if (chunk.length !== chunkSize || md5.ArrayBuffer.hash(chunk) !== expected) {
      throw new Error("Backup verification failed. Reconnect and try again.");
    }
    image.set(chunk, offset);
  }
  if (download.href) URL.revokeObjectURL(download.href);
  download.href = URL.createObjectURL(new Blob([image], { type: "application/octet-stream" }));
  download.download = "gaggiuino-screen-flash.bin";
  download.hidden = false;
  download.click();
  status.textContent = "Backup ready. Keep the downloaded file somewhere safe. ";
}

async function restore(loader, file) {
  const image = new Uint8Array(await file.arrayBuffer());
  if (image.length !== flashBytes) throw new Error("The backup must be exactly 16 MiB.");
  status.textContent = "Erasing the screen. Keep it connected.";
  await loader.eraseFlash();
  await loader.writeFlash({
    fileArray: [{ data: image, address: 0 }],
    flashMode: "keep",
    flashFreq: "keep",
    flashSize: "keep",
    eraseAll: false,
    compress: true,
    reportProgress: (_, written, total) => showProgress("Writing backup", written, total),
    calculateMD5Hash: (bytes) => md5.ArrayBuffer.hash(bytes),
  });
  status.textContent = "Backup restored and verified.";
}

async function connectScreen(loader, action) {
  if (action === "backup") {
    await loader.main();
  } else {
    await loader.detectChip();
    if (loader.chip.CHIP_NAME !== "ESP32-S3") throw new Error("This operation needs an ESP32-S3 screen.");
    checkSecurity(await loader.getSecurityInfo());
    if (loader.secureDownloadMode) throw new Error("Secure download mode prevents flashing this screen.");
    await loader.chip.postConnect(loader);
    await loader.runStub();
    if (action === "restore") await loader.changeBaud();
  }
  if (loader.chip.CHIP_NAME !== "ESP32-S3" || !loader.IS_STUB || await loader.detectFlashSize() !== "16MB") {
    throw new Error("This operation needs an ESP32-S3 with 16 MiB flash in download mode.");
  }
}

async function transfer(action, file) {
  if (busy) return;
  if (file && (!validBackup(file) || !window.confirm(
    'Erase the connected Sunton screen and restore "' + file.name + '"? Keep it connected until verification finishes.'
  ))) return;

  checkedPort = undefined;
  busy = true;
  updateControls();
  download.hidden = true;
  let transport;
  let approvedPort;
  const generation = connectionGeneration;
  try {
    status.textContent = "Select the screen’s CH340 port.";
    const port = await navigator.serial.requestPort();
    transport = new serialTools.Transport(port);
    const loader = new serialTools.ESPLoader({ transport, baudrate: 460800 });
    status.textContent = "Connecting to the screen…";
    await connectScreen(loader, action);
    if (generation !== connectionGeneration) throw new Error("USB connection changed. Try again.");
    if (action === "restore") await restore(loader, file);
    if (action === "backup") await backup(loader);
    try {
      await loader.after();
      if (action === "check") approvedPort = port;
    } catch {
      if (action === "check") throw new Error("Could not restart the screen. Reconnect and check again.");
      status.textContent += " Tap RST to restart the screen.";
    }
  } catch (error) {
    status.textContent = error.name === "NotFoundError" ? "No port selected." : String(error.message || error);
  } finally {
    progress.hidden = true;
    try {
      if (transport) await transport.disconnect();
    } catch {
      approvedPort = undefined;
      status.textContent += " Unplug and reconnect the USB cable before trying again.";
    }
    if (approvedPort && generation === connectionGeneration) {
      checkedPort = approvedPort;
      status.textContent = "Unlocked: ready to install";
    }
    busy = false;
    updateControls();
  }
}

async function install() {
  const port = checkedPort;
  if (!port || busy || !manifestPath) return;
  busy = true;
  checkedPort = undefined;
  updateControls();
  const generation = connectionGeneration;
  try {
    // Match ESP Web Tools 10.5.2 dist/connect.js, using only the checked port.
    await port.open({ baudRate: 115200, bufferSize: 8192 });
    try {
      if (generation !== connectionGeneration) throw new Error("USB connection changed.");
      installDialog = document.createElement("ewt-install-dialog");
      installDialog.port = port;
      installDialog.manifestPath = manifestPath;
      const closed = new Promise(resolve => installDialog.addEventListener("closed", resolve, { once: true }));
      status.textContent = "";
      document.body.appendChild(installDialog);
      await closed;
    } finally {
      installDialog = undefined;
      if (port.readable) await port.close();
    }
  } catch (error) {
    status.textContent = error.message + " Check the screen again.";
  } finally {
    busy = false;
    updateControls();
  }
}

function invalidateConnection(event) {
  connectionGeneration++;
  checkedPort = undefined;
  if (installDialog && (event.type === "pagehide" ||
      (event.type === "disconnect" && event.target === installDialog.port))) {
    installDialog._closeDialog();
  }
  status.textContent = "USB connection changed. Check the screen again.";
  updateControls();
}

byId("check").onclick = () => transfer("check");
byId("install").onclick = install;
byId("backup").onclick = () => transfer("backup");
byId("restore").onclick = () => {
  if (validBackup(fileInput.files[0])) transfer("restore", fileInput.files[0]);
};
fileInput.onchange = () => {
  status.textContent = fileInput.files.length && !validBackup(fileInput.files[0])
    ? "Choose a .bin file of exactly 16,777,216 bytes." : checkedPort ? "Unlocked: ready to install" : "";
  updateControls();
};

async function loadInstaller() {
  const response = await fetch("version.txt", { cache: "no-store" });
  if (!response.ok) throw new Error("Release unavailable");
  const version = (await response.text()).trim();
  const path = "firmware/" + encodeURIComponent(version) + "/manifest.json";
  const manifestResponse = await fetch(path);
  if (!manifestResponse.ok || (await manifestResponse.json()).version !== version) {
    throw new Error("Release manifest unavailable");
  }
  byId("version").textContent = version;
  if (serialSupported) {
    await import("https://cdn.jsdelivr.net/npm/esp-web-tools@10.5.2/dist/web/install-dialog-ChRWE6GU.js");
    manifestPath = path;
    updateControls();
  }
}

loadInstaller().catch(() => {
  byId("version").textContent = "unavailable (reload to try again)";
});
if (serialSupported) {
  navigator.serial.addEventListener("connect", invalidateConnection);
  navigator.serial.addEventListener("disconnect", invalidateConnection);
  window.addEventListener("pagehide", invalidateConnection);
  Promise.all([
    import("https://cdn.jsdelivr.net/npm/esptool-js@0.7.1/bundle.js"),
    import("https://cdn.jsdelivr.net/npm/spark-md5@3.0.2/+esm"),
  ]).then(([tools, hash]) => {
    serialTools = tools;
    md5 = hash.default;
    updateControls();
  }).catch(() => {
    byId("support").textContent = "Could not load the USB tools. Check your connection and reload.";
  });
} else {
  byId("support").textContent = "USB flashing requires Web Serial. Open this page in desktop Chrome or Edge over HTTPS or localhost.";
}
