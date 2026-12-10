#pragma once
#include "Arduino.h"
#define MSBFIRST 1
#define SPI_MODE0 0
class SPISettings { public: SPISettings(uint32_t,int,int) {} };
class SPIClass {
  uint8_t op=0,address=0,mask=0,phase=0;
  void mirror() { if(address==0x0F) regs[0x0E]=regs[0x0F]&0xE0; }
  void writeRegister(uint8_t next) {
    // DS20001801K 4-15: RXMnSIDL[4:2] nao existem, leem zero.
    if(address==0x21||address==0x25)next&=0xE3;
    // Filtros conservam EXIDE/bit3; bits4 e2 nao existem (4-10).
    if(address==0x01||address==0x05||address==0x09||
       address==0x11||address==0x15||address==0x19)next&=0xEB;
    if(address==0x28)next&=0xC7;
    regs[address]=next;
  }
public:
  uint8_t regs[256]={};
  bool acceptMode=true;
  int corruptReadAddress=-1;
  void begin() {}
  void beginTransaction(SPISettings) { phase=0; }
  void endTransaction() {}
  uint8_t transfer(uint8_t value) {
    if(phase++==0){op=value;if(op==0xC0){memset(regs,0,sizeof regs);regs[0x0E]=regs[0x0F]=0x80;}return 0;}
    if(op==0x03){if(phase==2){address=value;return 0;}const auto current=address++;return regs[current]^(current==corruptReadAddress?1:0);}
    if(op==0x02){if(phase==2){address=value;return 0;}writeRegister(value);if(acceptMode)mirror();address++;return 0;}
    if(op==0x05){
      if(phase==2)address=value;
      else if(phase==3)mask=value;
      else {writeRegister((regs[address]&~mask)|(value&mask));if(acceptMode)mirror();}
    }
    return 0;
  }
} inline SPI;
