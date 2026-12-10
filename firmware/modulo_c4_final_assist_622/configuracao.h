#pragma once
#include <Arduino.h>
namespace cfg {
constexpr uint8_t COURTESY_PIN=3, PWM_PIN=5;
constexpr uint32_t FADE_MS=2000, PULSE_HOLD_US=300000;
constexpr uint32_t CAN_FRESH_MS=2000;
// D4184/XY-MOS usual: sinal HIGH liga a carga; conferir no modulo real.
constexpr bool PWM_ACTIVE_HIGH=true;
// MIN,2,3,4,5,6,MAX: faixa ambiente baixa. Cortesia continua255.
constexpr uint8_t LEVEL_DUTY[7]={0,1,2,4,12,24,48};
// Entrada travada nao mantem a carga indefinidamente com ignicao desligada.
constexpr uint32_t COURTESY_LIMIT_MS=600000; // 10min; soltar entrada rearma
constexpr uint16_t PREF_SLOT0=0, PREF_SLOT1=16;
}
