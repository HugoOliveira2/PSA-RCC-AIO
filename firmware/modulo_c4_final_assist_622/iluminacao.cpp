#include <Arduino.h>
#include <EEPROM.h>
#include <stdio.h>
#include <string.h>
#include "configuracao.h"
#include "iluminacao.h"
#include "console.h"
#include "menu_experimento.h"
#ifdef ARDUINO_ARCH_AVR
#include <avr/io.h>
#include <avr/interrupt.h>
#endif

AsyncConsole notice;
extern MCP2515 bus;

namespace light {
volatile bool sawLow=false;
volatile uint32_t lastLowUs=0;
bool outputEnabled=true, preferenceKnown=false, ambientOn=false;
uint8_t level=3, duty=0, rampFrom=0, target=0;
uint32_t rampAt=0;
bool courtesy=false, courtesyLimited=false, monitor=false;
uint32_t courtesyAt=0, lastMonitor=0;
bool gotIgn=false, gotLights=false, sidelights=false;
uint8_t ignition=0;
uint32_t ignAt=0, lightsAt=0;
bool got361=false,present361=false,menuInfo=false,auth168=false;
uint32_t presentAt=0;
bool stateValid=false,stateOn=false;
uint8_t stateLevel=7;
uint32_t stateAt=0,requests=0,states=0,losses=0;
uint32_t acceptedRequests=0,rejectedRequests=0;
struct RequestEvent { uint32_t at;uint8_t bytes[8],dlc,applied; } requestEvents[2];
uint8_t eventHead=0,eventCount=0,lastRequestBytes[8]={},lastRequestDlc=0;
uint16_t eventDrops=0;
bool traceSeen=false,rxStatusPending=false;
bool testing=false;uint32_t testAt=0;
const char* origin="PADRAO";

// Preferencias usam bytes0..31; base RT6 continua nos ultimos40 bytes.
uint8_t nvData[16]={};int8_t nvSlot=-1;
uint16_t nvSeq=0, revision=0, writingRevision=0, committedRevision=0;
uint32_t changedAt=0;bool writing=false,nvAvailable=false,nvFault=false;
uint8_t nvCursor=0;uint16_t nvDestination=0;


void courtesyEdge() {
 // Ambas as bordas limitam o ultimo intervalo conhecido de nivel LOW.
 lastLowUs=micros();sawLow=true;
}
uint16_t crc(const uint8_t* p,uint8_t n) {
 uint16_t c=0xFFFF;
 for(uint8_t i=0;i<n;++i){c^=uint16_t(p[i])<<8;for(uint8_t b=0;b<8;++b)c=c&0x8000?(c<<1)^0x1021:c<<1;}
 return c;
}
bool readSlot(uint16_t address,uint8_t* p) {
 for(uint8_t i=0;i<16;++i)p[i]=EEPROM.read(address+i);
 return p[0]=='P'&&p[1]=='E'&&p[2]=='S'&&p[3]==1&&p[6]<=6&&p[7]<=1&&
   p[15]==0xA5&&crc(p,12)==(uint16_t(p[12])|(uint16_t(p[13])<<8));
}
void loadPreferences() {
 nvAvailable=EEPROM.length()>=72;
 if(!nvAvailable)return;
 uint8_t a[16],b[16];bool va=readSlot(cfg::PREF_SLOT0,a),vb=readSlot(cfg::PREF_SLOT1,b);
 if(!va&&!vb)return;
 uint16_t sa=uint16_t(a[4])|(uint16_t(a[5])<<8),sb=uint16_t(b[4])|(uint16_t(b[5])<<8);
 const bool chooseB=vb&&(!va||int16_t(sb-sa)>0);
 const uint8_t* chosen=chooseB?b:a;
 nvSlot=chooseB?1:0;nvSeq=chooseB?sb:sa;
 level=chosen[6];ambientOn=level>0;preferenceKnown=true;origin="EEPROM";
}
void setPreference(uint8_t nextLevel,bool on,const char* from) {
 if(nextLevel>6)return;
 on=nextLevel>0; // MIN desliga; ignorar ON/OFF da AIO.
 const bool changed=!preferenceKnown||level!=nextLevel||ambientOn!=on;
 level=nextLevel;ambientOn=on;preferenceKnown=true;origin=from;
 if(changed){++revision;changedAt=millis();menuPreferenceChanged();}
}
bool eepromReady() {
#ifdef ARDUINO_ARCH_AVR
 return !(EECR&_BV(EEPE));
#else
 return true;
#endif
}
bool startByte(uint16_t address,uint8_t value) {
 if(!eepromReady())return false;
 if(EEPROM.read(address)==value)return true;
#ifdef ARDUINO_ARCH_AVR
 // Inicio de UM byte, sem esperar3,3ms. RX continua sendo atendido.
 uint8_t savedSreg=SREG;cli();
 EEAR=address;EEDR=value;
 EECR|=_BV(EEMPE);EECR|=_BV(EEPE);
 SREG=savedSreg;
#else
 EEPROM.update(address,value);
#endif
 return true;
}
void savePoll() {
 if(!nvAvailable||nvFault)return;
 if(!writing) {
  if(revision==committedRevision||millis()-changedAt<2000)return;
  memset(nvData,0,sizeof(nvData));nvData[0]='P';nvData[1]='E';nvData[2]='S';nvData[3]=1;
  const uint16_t seq=nvSeq+1;nvData[4]=seq;nvData[5]=seq>>8;nvData[6]=level;nvData[7]=ambientOn;
  uint16_t c=crc(nvData,12);nvData[12]=c;nvData[13]=c>>8;nvData[15]=0xA5;
  nvDestination=nvSlot==0?cfg::PREF_SLOT1:cfg::PREF_SLOT0;
  writingRevision=revision;writing=true;nvCursor=0;
 }
 if(nvCursor==0) {if(startByte(nvDestination+15,0))++nvCursor;return;}
 if(nvCursor<=15) {if(startByte(nvDestination+nvCursor-1,nvData[nvCursor-1]))++nvCursor;return;}
 if(nvCursor==16) {if(startByte(nvDestination+15,0xA5))++nvCursor;return;}
 if(!eepromReady())return;
 uint8_t verify[16];
 if(!readSlot(nvDestination,verify)||memcmp(verify,nvData,16)){nvFault=true;writing=false;return;}
 nvSlot=nvDestination==cfg::PREF_SLOT0?0:1;nvSeq=uint16_t(nvData[4])|(uint16_t(nvData[5])<<8);
 committedRevision=writingRevision;writing=false;
}
void apply(uint8_t next) {
 if(next==duty)return;duty=next;
 analogWrite(cfg::PWM_PIN,cfg::PWM_ACTIVE_HIGH?next:255-next);
}
void advanceRamp(uint32_t now) {
 uint32_t elapsed=now-rampAt;
 if(elapsed>=cfg::FADE_MS){apply(target);return;}
 int32_t next=int32_t(rampFrom)+(int32_t(target)-rampFrom)*int32_t(elapsed)/int32_t(cfg::FADE_MS);
 apply(uint8_t(next));
}
void newTarget(uint8_t next,uint32_t now) {
 advanceRamp(now);
 if(next==target)return;
 rampFrom=duty;target=next;rampAt=now;
}
bool ignitionOn(uint32_t now){return gotIgn&&now-ignAt<=cfg::CAN_FRESH_MS&&ignition==1;}
bool courtesyInput() {
 // Expirar o evento tambem evita um pulso fantasma na volta de micros().
 noInterrupts();
 const bool low=digitalRead(cfg::COURTESY_PIN)==LOW;
 if(!low&&sawLow&&uint32_t(micros()-lastLowUs)>=cfg::PULSE_HOLD_US)sawLow=false;
 const bool detected=low||sawLow;
 interrupts();
 return detected;
}

}

void lightingSetup() {
 using namespace light;
 digitalWrite(cfg::PWM_PIN,cfg::PWM_ACTIVE_HIGH?LOW:HIGH);pinMode(cfg::PWM_PIN,OUTPUT);
 analogWrite(cfg::PWM_PIN,cfg::PWM_ACTIVE_HIGH?0:255);
 pinMode(cfg::COURTESY_PIN,INPUT_PULLUP);
 noInterrupts();lastLowUs=micros();sawLow=digitalRead(cfg::COURTESY_PIN)==LOW;interrupts();
 loadPreferences();
 if(!preferenceKnown){setPreference(3,true,"PADRAO");}
 rampAt=millis();
 attachInterrupt(digitalPinToInterrupt(cfg::COURTESY_PIN),courtesyEdge,CHANGE);
}
void lightingFeed(const can_frame &f) {
 using namespace light;
 if(f.can_dlc>8||(f.can_id&(CAN_EFF_FLAG|CAN_RTR_FLAG)))return;
 uint32_t now=millis();
 if(f.can_id==0xF6&&f.can_dlc==8){gotIgn=true;ignition=(f.data[0]>>3)&3;ignAt=now;}
 if(f.can_id==0x128&&f.can_dlc==8){gotLights=true;sidelights=f.data[0]&0x80;lightsAt=now;}
 if(f.can_id==0x361&&(f.can_dlc==6||f.can_dlc==8)) {
  got361=true;present361=f.data[0]&4;menuInfo=f.data[0]&0x80;presentAt=now;
 }
 if(f.can_id==0x168&&f.can_dlc==8)auth168=f.data[6]&0x40;
 if(f.can_id==0x260&&(f.can_dlc==7||f.can_dlc==8)) {
  ++states;stateLevel=(f.data[1]>>3)&7;stateOn=f.data[2]&1;
  stateValid=(f.data[1]&4)&&stateLevel<=6;stateAt=now;
 }
 if(f.can_id==0x15B) {
  ++requests;
  const uint8_t raw=f.can_dlc>=2?(f.data[1]>>3)&7:7;
  const bool valid=f.can_dlc==8&&(f.data[1]&4)&&raw<=6;
  if(valid){++acceptedRequests;setPreference(raw,raw>0,"AIO15B");}
  else ++rejectedRequests;
  if(monitor&&(!traceSeen||lastRequestDlc!=f.can_dlc||memcmp(lastRequestBytes,f.data,f.can_dlc))){
   if(eventCount==2){eventHead=(eventHead+1)&1;--eventCount;++eventDrops;}
   RequestEvent& e=requestEvents[(eventHead+eventCount)&1];
   e.at=now;e.dlc=f.can_dlc;e.applied=level;memcpy(e.bytes,f.data,f.can_dlc);++eventCount;
   memcpy(lastRequestBytes,f.data,f.can_dlc);lastRequestDlc=f.can_dlc;traceSeen=true;
  }
 }
}
void lightingCanLost(){light::gotIgn=light::gotLights=false;++light::losses;}
void lightingPoll(bool healthy) {
 using namespace light;const uint32_t now=millis();
 const bool detected=courtesyInput();
 if(detected&&!courtesy){courtesyAt=now;courtesyLimited=false;}
 if(!detected)courtesyLimited=false;
 courtesy=detected;
 if(courtesy&&!ignitionOn(now)&&now-courtesyAt>=cfg::COURTESY_LIMIT_MS)courtesyLimited=true;
 const uint8_t effectiveLevel=level;const bool effectiveOn=level>0;
 if(testing&&now-testAt>=10000)testing=false;
 const bool nightAllowed=healthy&&ignitionOn(now)&&gotLights&&sidelights&&now-lightsAt<=cfg::CAN_FRESH_MS;
 const uint8_t next=testing?128:(courtesy&&!courtesyLimited?255:
    (nightAllowed&&preferenceKnown&&effectiveOn?cfg::LEVEL_DUTY[effectiveLevel]:0));
 if(outputEnabled)newTarget(next,now);
 else {target=rampFrom=0;apply(0);rampAt=now;}
 savePoll();
 // O rastreio nao espera UART nem toma o lugar de RX pendente no MCP.
 if(monitor&&!bus.checkReceive()){
  if(eventCount&&notice.freeSpace()>=180){
   const RequestEvent& e=requestEvents[eventHead];
   notice.print(F("REQ15B ms="));notice.print(e.at);notice.print(F(" dlc="));notice.print((unsigned int)e.dlc);
   notice.print(F(" hex="));
   for(uint8_t i=0;i<e.dlc;++i){
    uint8_t high=e.bytes[i]>>4,low=e.bytes[i]&15;
    notice.write(high<10?'0'+high:'A'+high-10);notice.write(low<10?'0'+low:'A'+low-10);
   }
   const uint8_t raw=e.dlc>=2?(e.bytes[1]>>3)&7:7;
   notice.print(F(" raw="));notice.print(e.dlc>=2?int(raw):-1);
   notice.print(F(" flag="));notice.print(bool(e.dlc>=2&&(e.bytes[1]&4)));
   notice.print(F(" valido="));notice.print(bool(e.dlc==8&&(e.bytes[1]&4)&&raw<=6));
   notice.print(F(" aplicado="));notice.println((unsigned int)e.applied);
   eventHead=(eventHead+1)&1;--eventCount;
  }
  if(now-lastMonitor>=1000&&notice.freeSpace()>=230){lastMonitor=now;lightingCompactStatus();rxStatusPending=true;}
  if(rxStatusPending&&notice.freeSpace()>=150){lightingRxStatus();rxStatusPending=false;}
 }
}
void lightingStatus() {
 using namespace light;
 notice.print(F("LUZ cortesia="));notice.print(courtesy);
 notice.print(F(" limite="));notice.print(courtesyLimited);
 notice.print(F(" PWM="));notice.print(outputEnabled);
 notice.print(F(" duty="));notice.print((unsigned int)duty);
 notice.print(F(" alvo="));notice.println((unsigned int)target);
 notice.print(F("AMB ligado="));notice.print(ambientOn);
 notice.print(F(" nivel="));notice.print((unsigned int)level);
 notice.print(F(" fonte="));notice.print(origin);
 notice.print(F(" NV="));notice.print(nvFault?F("FALHA"):(writing?F("GRAVANDO"):F("OK")));
 notice.print(F(" pres361="));notice.print(got361?int(present361):-1);
 notice.print(F(" aut168="));notice.println(auth168);
 notice.print(F("CAN pedidos15B="));notice.print(requests);
 notice.print(F(" estado260="));notice.print(stateValid);
 notice.print(F(" nivel260="));notice.print((unsigned int)stateLevel);
 notice.print(F(" on260="));notice.print(stateOn);
 notice.print(F(" perdas="));notice.print(losses);
 notice.print(F(" logs_descartados="));notice.println(notice.dropped);
}
void lightingCompactStatus() {
 using namespace light;
 notice.print(F("PWM duty="));notice.print((unsigned int)duty);
 notice.print(F(" alvo="));notice.print((unsigned int)target);
 notice.print(F(" habilitado="));notice.print(outputEnabled);
 notice.print(F(" cortesia="));notice.print(courtesy);
 notice.print(F(" limite="));notice.print(courtesyLimited);
 notice.print(F(" normalConhecido="));notice.print(preferenceKnown);
 notice.print(F(" normalNivel="));notice.print((unsigned int)level);
 notice.print(F(" normalOn="));notice.print(ambientOn);
 notice.print(F(" perdas="));notice.print(losses);
 notice.print(F(" logs_descartados="));notice.println(notice.dropped);
}
bool lightingCommand(const char* command) {
 using namespace light;
 if(menuCommand(command))return true;
 if(!strcmp(command,"!RX15B")){lightingRxStatus();return true;}
 if(!strcmp(command,"!PWMON")){outputEnabled=true;testing=false;notice.println(F("# PWM ON"));return true;}
 if(!strcmp(command,"!PWMOFF")){outputEnabled=testing=false;target=rampFrom=0;apply(0);notice.println(F("# PWM OFF"));return true;}
 if(!strcmp(command,"!TESTPWM")){testing=true;outputEnabled=true;testAt=millis();notice.println(F("# TESTPWM 10s"));return true;}
 if(strlen(command)==11&&!strncmp(command,"!AMBLEVEL ",10)&&command[10]>='0'&&command[10]<='6'){
   setPreference(command[10]-'0',true,"SERIAL");notice.println(F("# NIVEL OK"));return true;}
 if(!strcmp(command,"!AMBOFF")){setPreference(0,false,"SERIAL");notice.println(F("# MIN OFF"));return true;}
 if(!strcmp(command,"!AMBON")){setPreference(level?level:3,true,"SERIAL");notice.println(F("# AMBIENTE ON"));return true;}
 if(!strcmp(command,"!MONON")||!strcmp(command,"!MONOFF")){
   monitor=!strcmp(command,"!MONON");eventHead=eventCount=0;traceSeen=rxStatusPending=false;
   notice.println(monitor?F("# MON ON"):F("# MON OFF"));return true;}
 return false;
}
void lightingSilence(){light::monitor=false;light::eventHead=light::eventCount=0;light::rxStatusPending=false;}

void lightingRxStatus(){
 using namespace light;
 notice.print(F("RX15B total="));notice.print(requests);
 notice.print(F(" validos="));notice.print(acceptedRequests);
 notice.print(F(" invalidos="));notice.print(rejectedRequests);
 notice.print(F(" eventos_perdidos="));notice.println(eventDrops);
}

bool lightingPreference(uint8_t &level, bool &on) {
 if(!light::preferenceKnown)return false;
 level=light::level;on=light::ambientOn;return true;
}
