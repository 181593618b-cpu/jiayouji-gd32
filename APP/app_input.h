#ifndef __APP_INPUT_H__
#define __APP_INPUT_H__

#include <stdint.h>

typedef enum {
    KEY_NONE = 0,

    KEY_DIGIT_9,
    KEY_DIGIT_6,
    KEY_DIGIT_3,
    KEY_DIGIT_0,
    KEY_DIGIT_8,
    KEY_DIGIT_5,
    KEY_DIGIT_2,
    KEY_CLEAR,

    KEY_DIGIT_7,
    KEY_DIGIT_4,
    KEY_DIGIT_1,

    KEY_SET,
    KEY_MODE,
    KEY_CONFIRM,
    KEY_DOT,
    KEY_STOP,
    KEY_DIGIT_3_LONG,
} KeyID_t;

KeyID_t MapScanToKeyID(uint8_t row, uint8_t scan);
int KeyID_ToDigit(KeyID_t k);

#endif
