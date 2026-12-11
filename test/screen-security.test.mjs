import assert from "node:assert/strict";
import test from "node:test";
import { checkSecurity } from "../flasher/screen-security.mjs";

test("ESP32-S3 encryption parity and secure boot independently block writes", () => {
  // Field values 1, 3 and 7 have one, two and three bits set, respectively.
  for (const [flashCryptCnt, encrypted] of [false, true, true, false, true, false, false, true].entries()) {
    for (const secureBoot of [false, true]) {
      const check = () => checkSecurity({ flashCryptCnt, parsedFlags: { SECURE_BOOT_EN: secureBoot } });
      if (encrypted || secureBoot) assert.throws(check, /screen is locked/);
      else assert.doesNotThrow(check);
    }
  }
});

test("incomplete or unexpected ROM security fields refuse writes", () => {
  for (const flashCryptCnt of [undefined, -1, 8, 1.5]) {
    assert.throws(() => checkSecurity({ flashCryptCnt, parsedFlags: { SECURE_BOOT_EN: false } }));
  }
  assert.throws(() => checkSecurity({ flashCryptCnt: 0 }));
});
