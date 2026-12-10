#pragma once
#include <stdint.h>

namespace canRx {
// RXF0/1: MASK0. RXF2..5: MASK1; 260/664 compartilham grupo.
// B6/F6 e128/168 usam pares.350/361/364 cabem no mesmo grupo MASK1.
// Inclui resposta664; IDs vizinhos continuam validados pelo despachante.
constexpr uint16_t MASK0=0x7BF, MASK1=0x3CA;
constexpr uint16_t FILTERS[6]={0x0B6,0x128,0x15B,0x227,0x260,0x350};
}
