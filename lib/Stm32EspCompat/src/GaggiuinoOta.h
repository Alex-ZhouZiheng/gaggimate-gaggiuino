#pragma once
#include <cstddef>
#include <cstdint>

// Controller firmware update for the U585: UpdateClass (Update.h) writes the new image into the inactive flash bank
// (always mapped at 0x08100000), checks it, then toggles FLASH_OPTR.SWAP_BANK and reloads the option bytes, so the
// next boot runs the new bank from 0x08000000. The previous image stays untouched in the other bank.
//
// The handoff across the option-byte reload lives in TAMP backup registers. They survive system and OBL resets but
// not a power loss, which simply keeps whichever bank is active.
//   Swapping    : image verified, SWAP_BANK programmed, reload pending
//   Trial       : the new image booted from our reload. If an IWDG, WWDG or software reset (crash) ends the boot
//                 before confirm(), the next boot swaps back
//   RollingBack : trial failed, SWAP_BANK programmed back, reload pending
//   RolledBack  : the old image is running again; reported until the next update
namespace coffee::ota {
enum class Boot { Normal, Trial, RolledBack };

// Once in setup(), before configureOptions(). May not return: it finishes an interrupted swap or starts a rollback.
Boot boot(uint32_t resetFlags);
// An OBL reset that our own swap or rollback caused, leaving exactly this OPTR.
bool expectedOptionReload(uint32_t optr);
bool trialPending();
// The new image is healthy: keep it.
void confirm();

// For UpdateClass.
bool armSwap(); // record the handoff and program SWAP_BANK; true when OPTR holds the toggled bit
bool launchPending();
[[noreturn]] void launch(); // outputs off, reload the option bytes (resets into the other bank)
} // namespace coffee::ota
