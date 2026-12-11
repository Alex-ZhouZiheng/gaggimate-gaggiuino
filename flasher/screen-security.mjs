// esptool v4.8.1, ESP32-S3: EFUSE_BASE (0x60007000), SPI_BOOT_CRYPT_CNT
// (+0x34, 0x7 << 18) and SECURE_BOOT_EN (+0x38, 1 << 20):
// https://github.com/espressif/esptool/blob/v4.8.1/esptool/targets/esp32s3.py#L47-L74
// https://github.com/espressif/esptool/blob/v4.8.1/esptool/targets/esp32s3.py#L277-L281
// https://github.com/espressif/esptool/blob/v4.8.1/esptool/targets/esp32.py#L183-L189
// esptool-js 0.7.1 getSecurityInfo() returns these fields already extracted
// by the ROM, including in secure download mode where registers cannot be read.
export function checkSecurity({ flashCryptCnt, parsedFlags }) {
  const secureBoot = parsedFlags?.SECURE_BOOT_EN;
  if (!Number.isInteger(flashCryptCnt) || flashCryptCnt < 0 || flashCryptCnt > 7 ||
      typeof secureBoot !== "boolean") {
    throw new Error("Could not verify the screen’s security settings. Nothing was written.");
  }
  let encrypted = false;
  for (let bits = flashCryptCnt; bits; bits >>>= 1) {
    if (bits & 1) encrypted = !encrypted;
  }
  if (encrypted || secureBoot) {
    const protections = [encrypted && "flash encryption", secureBoot && "secure boot"].filter(Boolean);
    throw new Error("This screen is locked (" + protections.join(" and ") + "). It may be from an approved " +
      "Gaggiuino supplier. Installing GaggiMate would brick it. Nothing was written.");
  }
}
