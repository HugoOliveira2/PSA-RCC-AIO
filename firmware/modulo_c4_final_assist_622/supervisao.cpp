#include <Arduino.h>
#include "supervisao.h"
#ifdef ARDUINO_ARCH_AVR
#include <avr/wdt.h>
#include <avr/io.h>
// Antes da inicializacao de RAM. O alvo e Uno/Optiboot, que tambem
// desabilita o WDT antes de entrar na aplicacao apos um reset.
void disableEarlyWatchdog() __attribute__((naked, used, section(".init3")));
void disableEarlyWatchdog(){MCUSR=0;wdt_disable();}
void supervisorSetup(){wdt_enable(WDTO_2S);}
void supervisorFeed(){wdt_reset();}
#else
// O teste host verifica a recuperacao CAN; nao simula o WDT fisico.
void supervisorSetup(){}
void supervisorFeed(){}
#endif
