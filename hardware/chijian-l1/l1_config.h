#pragma once
// Set to 1 only AFTER supplier confirms the exact M8xx register protocol,
// 19200 baud/address 0, power/logic/harness, and after bench acceptance.
// Default build cannot transmit any laser command.
#ifndef L1_ENABLE_M8XX
#define L1_ENABLE_M8XX 0
#endif
constexpr int L1_SDA=4,L1_SCL=5,L1_RX=6,L1_TX=7;
constexpr int L1_ARM=3,L1_MEASURE=10,L1_CAL=0;
constexpr int L1_OLED_ADDR=0x3C;
constexpr int L1_ACCEL_ADDR=0x18;
