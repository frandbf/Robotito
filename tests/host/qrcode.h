// QRCode falso (tests/host): nunca arma el código, así la boca no dibuja el QR.
#pragma once
#include <stdint.h>
#define ECC_LOW 0
typedef struct QRCode { uint8_t version, ecc, mode, mask, size; uint8_t *modules; } QRCode;
inline uint16_t qrcode_getBufferSize(uint8_t version) { return (uint16_t)(((4 * version + 17) * (4 * version + 17) + 7) / 8); }
inline int8_t qrcode_initText(QRCode *, uint8_t *, uint8_t, uint8_t, const char *) { return -1; }
inline bool qrcode_getModule(QRCode *, uint8_t, uint8_t) { return false; }
