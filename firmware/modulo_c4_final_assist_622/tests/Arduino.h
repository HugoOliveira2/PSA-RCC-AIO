#pragma once
#include <stdint.h>
#include <string>
#include <deque>
#include <vector>
#include <sstream>
class __FlashStringHelper;
#define F(x) reinterpret_cast<const __FlashStringHelper*>(x)
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define CHANGE 3
#define HEX 16
#define CAN_EFF_FLAG 0x80000000UL
#define CAN_RTR_FLAG 0x40000000UL
#define CAN_EFF_MASK 0x1FFFFFFFUL
#define CAN_SFF_MASK 0x7FFUL
inline int gpio[32] = {};
inline void pinMode(int p,int mode) { if(mode==INPUT_PULLUP) gpio[p]=HIGH; }
inline void digitalWrite(int p,int v) { gpio[p]=v; }
inline int digitalRead(int p) { return gpio[p]; }
inline void analogWrite(int p,int v) { gpio[p]=v; }
#define _MCP2515_H_
inline uint64_t clockUs = 0;
inline uint32_t millis() { return uint32_t(clockUs / 1000); }
inline uint32_t micros() { return uint32_t(clockUs); }
inline void (*pinInterrupt[32])() = {};
inline int digitalPinToInterrupt(int p) { return p; }
inline void attachInterrupt(int p,void (*handler)(),int) { pinInterrupt[p]=handler; }
inline void noInterrupts() {}
inline void interrupts() {}
struct SerialMock {
  std::deque<char> input;
  std::string output;
  void begin(unsigned long) {}
  int available() { return (int)input.size(); }
  int capacity=64;
  int availableForWrite() { return capacity; }
  int read() { const char c = input.front(); input.pop_front(); return c; }
  void write(char c) { output += c; }
  void write(const uint8_t* bytes, int count) { output.append((const char*)bytes,count); }
  void print(const __FlashStringHelper* p) { output += reinterpret_cast<const char*>(p); }
  template<class T> void print(T value) { std::ostringstream s; s << value; output += s.str(); }
  template<class T> void print(T value,int radix) { std::ostringstream s; if(radix==16)s<<std::hex; s<<(unsigned long)value;output+=s.str(); }
  void println() { output += "\n"; }
  template<class T> void println(T value) { print(value); output += '\n'; }
} inline Serial;
class Print {
public:
  virtual ~Print()=default;
  virtual size_t write(uint8_t)=0;
  void print(const __FlashStringHelper* p) { print(reinterpret_cast<const char*>(p)); }
  void print(const char* p) { while(*p)write(uint8_t(*p++)); }
  void print(uint8_t value) { print((unsigned int)value); }
  template<class T> void print(T value) { std::ostringstream s;s<<value;print(s.str().c_str()); }
  template<class T> void println(T value) { print(value);write('\n'); }
};
struct can_frame { uint32_t can_id; uint8_t can_dlc; uint8_t data[8]; };
enum { CAN_500KBPS, CAN_125KBPS, MCP_8MHZ };
inline int mcpInstances=0;
class MCP2515 {
public:
  enum ERROR { ERROR_OK, ERROR_NOMSG, ERROR_FAILTX };
  enum MASK { MASK0, MASK1 };
  enum RXF { RXF0, RXF1, RXF2, RXF3, RXF4, RXF5 };
  enum TXBn { TXB0, TXB1, TXB2 };
  enum { CANINTF_TX0IF=0x04, CANINTF_TX1IF=0x08, CANINTF_TX2IF=0x10 };
  enum { EFLG_TXBO=32, EFLG_TXEP=16, EFLG_RXEP=8, EFLG_RX0OVR=64, EFLG_RX1OVR=128 };
  std::deque<can_frame> input;
  std::vector<can_frame> sent;
  uint8_t flags=0, interrupts=0;
  bool offline=false, complete=true, config=true;
  bool lostConfiguration=false;
  uint8_t suppressCompletion=0, lastAbort=255;
  uint8_t priority[3]={0,0,0},txControl=0;
  TXBn failBuffer=TXB2;
  bool failLoad=false,failPriority=false;
  std::vector<TXBn> buffers;
  std::vector<TXBn> aborts;
  int bitrate=-1, resetCount=0, configCount=0;
  uint16_t masks[2]={},filters[6]={};
  MCP2515(uint8_t, uint32_t) { ++mcpInstances; }
  ERROR reset() { ++resetCount; input.clear(); flags=interrupts=0; config=true; lostConfiguration=false; return offline?ERROR_FAILTX:ERROR_OK; }
  bool configurationHealthy() {return !offline&&!lostConfiguration&&bitrate==CAN_125KBPS;}
  ERROR setBitrate(int b, int) { bitrate=b; return ERROR_OK; }
  ERROR setFilterMask(MASK index,bool,uint16_t value) { masks[index]=value;return ERROR_OK; }
  ERROR setFilter(RXF index,bool,uint16_t value) { filters[index]=value;return ERROR_OK; }
  bool accepts(uint16_t id) const {
    for(uint8_t i=0;i<6;++i) {
      const auto mask=masks[i<2?0:1];
      if((id&mask)==(filters[i]&mask))return true;
    }
    return false;
  }
  bool checkReceive() {return !input.empty();}
  ERROR setListenOnlyMode() { config=true; return offline?ERROR_FAILTX:ERROR_OK; }
  ERROR setNormalOneShotMode() { config=false; return ERROR_OK; }
  ERROR setNormalMode() { config=false; return offline?ERROR_FAILTX:ERROR_OK; }
  ERROR setConfigMode() { ++configCount; config=true; return offline?ERROR_FAILTX:ERROR_OK; }
  uint8_t readTxControl(TXBn) {return txControl;}
  ERROR setTxPriority(TXBn buffer,uint8_t value) {priority[buffer]=value;return failPriority?ERROR_FAILTX:ERROR_OK;}
  ERROR abortTxBuffer(TXBn buffer) {
    lastAbort=buffer;aborts.push_back(buffer);interrupts &= ~(4<<buffer);
    return offline?ERROR_FAILTX:ERROR_OK;
  }
  void clearTXInterrupts() { interrupts=0; }
  void clearTXInterrupts(uint8_t mask) { interrupts &= ~mask; }
  uint8_t getInterrupts() { return interrupts; }
  uint8_t getErrorFlags() { return flags; }
  uint8_t getStatus() { return interrupts ? 8 : 0; }
  uint8_t errorCountRX() { return 0; }
  uint8_t errorCountTX() { return 0; }
  void clearInterrupts() { interrupts=0; }
  void clearRXnOVRFlags() { flags &= ~(EFLG_RX0OVR|EFLG_RX1OVR); }
  ERROR sendMessage(const can_frame* f) { return sendMessage(TXB0,f); }
  ERROR sendMessage(TXBn buffer,const can_frame* f) {
    if (offline) return ERROR_FAILTX;
    sent.push_back(*f);buffers.push_back(buffer); const uint8_t flag=4<<buffer;
    if(complete && !(suppressCompletion&flag)) interrupts |= flag; return failLoad&&buffer==failBuffer?ERROR_FAILTX:ERROR_OK;
  }
  ERROR readMessage(can_frame* f) {
    while(!input.empty()&&!accepts(input.front().can_id&CAN_SFF_MASK))input.pop_front();
    if(input.empty()) return ERROR_NOMSG;
    *f=input.front();input.pop_front();return ERROR_OK;
  }
};
