#ifndef NANOPBCOMM_COMM_CONFIG_H
#define NANOPBCOMM_COMM_CONFIG_H

// GM_HAS_BLE=0 builds the controller side without NimBLE (MCUs with no radio, e.g. the STM32 Gaggiuino port):
// BleServerTransport becomes an inert stub and UART is the only link.
#ifndef GM_HAS_BLE
#define GM_HAS_BLE 1
#endif

#endif // NANOPBCOMM_COMM_CONFIG_H
