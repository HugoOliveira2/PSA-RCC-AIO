#ifndef C4_FINAL_CONSOLE_H
#define C4_FINAL_CONSOLE_H
#include <Arduino.h>

// Print apenas enfileira. O loop drena sem esperar a UART liberar espaco.
class AsyncConsole : public Print {
  char bytes[256];
  bool quiet=true;
  uint16_t head=0,tail=0;
public:
  uint32_t dropped=0;
  void setQuiet(bool value){quiet=value;head=tail=0;}
  uint16_t freeSpace() const {
    return head>=tail?sizeof(bytes)-1-(head-tail):tail-head-1;
  }
  size_t write(uint8_t value) override {
    if(quiet)return 1;
    uint16_t next=head+1;
    if(next==sizeof(bytes))next=0;
    if(next==tail){++dropped;return 0;}
    bytes[head]=value;head=next;return 1;
  }
  void poll() {
    if(quiet)return;
    for(uint8_t budget=0;budget<24&&head!=tail;++budget) {
      if(Serial.availableForWrite()<=0)break;
      Serial.write(uint8_t(bytes[tail]));
      if(++tail==sizeof(bytes))tail=0;
    }
  }
};
extern AsyncConsole notice;
#endif
