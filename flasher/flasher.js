const flashBytes = 0x1000000;
const byId = (id) => document.getElementById(id);
const fileInput = byId("file");
const status = byId("status");
const progress = byId("progress");
const download = byId("download");
const serialSupported = window.isSecureContext && "serial" in navigator && !/Android/.test(navigator.userAgent);
let serialTools;
let md5;
let installerReady = false;
let busy = false;

function validBackup(file) {
  return file && file.size === flashBytes && /\.bin$/i.test(file.name);
}

function updateControls() {
  const available = serialSupported && !busy;
  byId("install").disabled = !(available && installerReady);
  byId("installer").inert = byId("install").disabled;
  byId("backup").disabled = fileInput.disabled = !(available && serialTools);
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

async function transfer(file) {
  if (busy) return;
  if (file && (!validBackup(file) || !window.confirm(
    'Erase the connected Sunton screen and restore "' + file.name + '"? Keep it connected until verification finishes.'
  ))) return;

  busy = true;
  updateControls();
  download.hidden = true;
  let transport;
  try {
    status.textContent = "Select the screen’s CH340 port.";
    const port = await navigator.serial.requestPort();
    transport = new serialTools.Transport(port);
    const loader = new serialTools.ESPLoader({ transport, baudrate: 460800 });
    status.textContent = "Connecting to the screen…";
    await loader.main();
    if (loader.chip.CHIP_NAME !== "ESP32-S3" || !loader.IS_STUB || await loader.detectFlashSize() !== "16MB") {
      throw new Error("This operation needs an ESP32-S3 with 16 MiB flash in download mode.");
    }
    if (file) await restore(loader, file);
    else await backup(loader);
    try {
      await loader.after();
    } catch {
      status.textContent += " Tap RST to restart the screen.";
    }
  } catch (error) {
    status.textContent = error.name === "NotFoundError" ? "No port selected." : String(error.message || error);
  } finally {
    progress.hidden = true;
    try {
      if (transport) await transport.disconnect();
    } catch {
      status.textContent += " Unplug and reconnect the USB cable before trying again.";
    }
    busy = false;
    updateControls();
  }
}

byId("backup").onclick = () => transfer();
byId("restore").onclick = () => {
  if (validBackup(fileInput.files[0])) transfer(fileInput.files[0]);
};
fileInput.onchange = () => {
  status.textContent = fileInput.files.length && !validBackup(fileInput.files[0])
    ? "Choose a .bin file of exactly 16,777,216 bytes." : "";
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
    byId("installer").setAttribute("manifest", path);
    await import("https://cdn.jsdelivr.net/npm/esp-web-tools@10.5.2/dist/web/install-button.js");
    installerReady = true;
    updateControls();
  }
}

loadInstaller().catch(() => {
  byId("version").textContent = "unavailable (reload to try again)";
});
if (serialSupported) {
  Promise.all([
    import("https://cdn.jsdelivr.net/npm/esptool-js@0.7.1/bundle.js"),
    import("https://cdn.jsdelivr.net/npm/spark-md5@3.0.2/+esm"),
  ]).then(([tools, hash]) => {
    serialTools = tools;
    md5 = hash.default;
    updateControls();
  }).catch(() => {
    byId("support").textContent = "Could not load the USB backup and restore tools. Check your connection and reload.";
  });
} else {
  byId("support").textContent = "USB flashing requires Web Serial. Open this page in desktop Chrome or Edge over HTTPS or localhost.";
}
