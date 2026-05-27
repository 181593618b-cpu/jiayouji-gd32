#include "app_input.h"

KeyID_t MapScanToKeyID(uint8_t row, uint8_t scan)
{
    if (row == 0) {
        switch (scan) {
            case 0x01: return KEY_DIGIT_9;
            case 0x02: return KEY_DIGIT_6;
            case 0x04: return KEY_DIGIT_3;
            case 0x08: return KEY_DIGIT_0;
            case 0x10: return KEY_DIGIT_8;
            case 0x20: return KEY_DIGIT_5;
            case 0x40: return KEY_DIGIT_2;
            case 0x80: return KEY_CLEAR;
            default: return KEY_NONE;
        }
    } else if (row == 1) {
        switch (scan) {
            case 0x01: return KEY_DIGIT_7;
            case 0x02: return KEY_DIGIT_4;
            case 0x04: return KEY_DIGIT_1;
            case 0x40: return KEY_SET;
            case 0x80: return KEY_MODE;
            case 0x08: return KEY_CONFIRM;
            case 0x10: return KEY_DOT;
            case 0x20: return KEY_STOP;
            default: return KEY_NONE;
        }
    }
    return KEY_NONE;
}

int KeyID_ToDigit(KeyID_t k)
{
    switch (k) {
        case KEY_DIGIT_0: return 0;
        case KEY_DIGIT_1: return 1;
        case KEY_DIGIT_2: return 2;
        case KEY_DIGIT_3: return 3;
        case KEY_DIGIT_4: return 4;
        case KEY_DIGIT_5: return 5;
        case KEY_DIGIT_6: return 6;
        case KEY_DIGIT_7: return 7;
        case KEY_DIGIT_8: return 8;
        case KEY_DIGIT_9: return 9;
        default: return -1;
    }
}
