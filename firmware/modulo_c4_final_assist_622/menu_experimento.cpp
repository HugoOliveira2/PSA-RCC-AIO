// Anuncios corretivos automaticos; nao e simulacao de BSI nem ponte.
#include <Arduino.h>
#include <string.h>
#include "menu_experimento.h"
#include "iluminacao.h"
#include "diagnostico.h"
#include "console.h"

namespace menuAuto {
MCP2515* controller=nullptr;
bool allowed=true,running=false,pending=false,failed=false;
bool preferenceQueued=false;
uint8_t current=0,next=0;
uint32_t startedAt=0;
uint16_t sent=0,completed=0,expired=0;
uint16_t superseded=0;
struct Slot {
  can_frame source;
  uint32_t at=0,echoAt=0;
  uint8_t echo[8]={},echoDlc=0;
  bool seen=false,queued=false;
} slots[3];
int8_t index(const can_frame& f){
 if(f.can_dlc>8||(f.can_id&(CAN_EFF_FLAG|CAN_RTR_FLAG)))return -1;
 if(f.can_id==0x361&&(f.can_dlc==6||f.can_dlc==8))return 0;
 if(f.can_id==0x168&&f.can_dlc==8)return 1;
 if(f.can_id==0x260&&(f.can_dlc==7||f.can_dlc==8))return 2;
 return -1;
}
uint16_t age(uint8_t i){return i==1?40:100;}
bool fresh(uint8_t i,uint32_t now){return slots[i].seen&&now-slots[i].at<=uint32_t(i==1?1000:1500);}
bool corrected(uint8_t i,can_frame& f){
 f=slots[i].source;
 if(i==0)f.data[0]|=4;
 else if(i==1)f.data[6]|=0x40;
 else {
   uint8_t level;bool on;
   if(!(f.data[1]&4)||!lightingPreference(level,on))return false;
   f.data[1]=(f.data[1]&0xC7)|(level<<3);
   // O controle permanece habilitado na tela. MIN zera somente o PWM;
   // nao depender do botao ON/OFF para voltar a ajustar intensidade.
   f.data[2]=(f.data[2]&0xFE)|1;
 }
 return memcmp(f.data,slots[i].source.data,f.can_dlc)!=0;
}
void fault(){failed=true;menuCriticalFailure();}
}

bool menuSetup(MCP2515* c){
 menuAuto::controller=c;
 menuAuto::running=menuAuto::pending=menuAuto::failed=false;
 menuAuto::preferenceQueued=false;
 menuAuto::current=menuAuto::next=0;
 for(uint8_t i=0;i<3;++i)menuAuto::slots[i]=menuAuto::Slot{};
 if(c->setTxPriority(MCP2515::TXB0,3)!=MCP2515::ERROR_OK||
    c->setTxPriority(MCP2515::TXB1,2)!=MCP2515::ERROR_OK||
    c->setTxPriority(MCP2515::TXB2,1)!=MCP2515::ERROR_OK){menuAuto::failed=true;return false;}
 return true;
}
bool menuRunning(){return menuAuto::running;}
void menuPreferenceChanged(){
 using namespace menuAuto;
 if(!controller)return;
 // Atualizar260 mesmo sem aguardar outro260 original da BSI.
 // Uma copia antiga ainda pendente nunca deve suceder a nova preferencia.
 Slot& s=slots[2];s.queued=s.seen;preferenceQueued=s.seen;
 if(!pending||current!=2)return;
 if(controller->getInterrupts()&MCP2515::CANINTF_TX2IF){
   controller->clearTXInterrupts(MCP2515::CANINTF_TX2IF);++completed;
 }else{
   if(controller->abortTxBuffer(MCP2515::TXB2)!=MCP2515::ERROR_OK){fault();return;}
   s.echoDlc=0;++superseded;
 }
 pending=false;
}
bool menuTransportStopped(){
 using namespace menuAuto;
 running=false;
 preferenceQueued=false;
 for(uint8_t i=0;i<3;++i){slots[i].queued=false;slots[i].seen=false;}
 const bool ok=!pending||controller->abortTxBuffer(MCP2515::TXB2)==MCP2515::ERROR_OK;
 pending=false;
 return ok;
}
bool menuFeed(const can_frame& f){
 using namespace menuAuto;
 const int8_t i=index(f);if(i<0)return true;
 Slot& s=slots[i];const uint32_t now=millis();
 if(s.echoDlc==f.can_dlc&&now-s.echoAt<150&&!memcmp(s.echo,f.data,f.can_dlc))return false;
 s.source=f;s.at=now;s.seen=true;s.queued=true;
 return true;
}
void menuPoll(){
 using namespace menuAuto;
 const uint32_t now=millis();
 const bool use=allowed&&!failed&&menuCanUse()&&fresh(0,now)&&fresh(1,now)&&fresh(2,now);
 if(!use){
   if((running||pending)&&!menuTransportStopped()){fault();return;}
   if(!menuClimateActive()&&!diagnosticActive()&&!menuCanFault())controller->setListenOnlyMode();
   return;
 }
 if(!running){
   if(controller->setNormalMode()!=MCP2515::ERROR_OK){fault();return;}
   running=true;
   for(uint8_t i=0;i<3;++i)slots[i].queued=true;
 }
 if(pending){
   if(controller->getInterrupts()&MCP2515::CANINTF_TX2IF){
     controller->clearTXInterrupts(MCP2515::CANINTF_TX2IF);pending=false;++completed;
   }else if(now-startedAt>=100||(current==1&&now-slots[current].echoAt>40)){
     if(controller->abortTxBuffer(MCP2515::TXB2)!=MCP2515::ERROR_OK){fault();return;}
     pending=false;++expired;
     if(now-startedAt>=100){fault();return;}
   }
 }
 if(pending)return;
 for(uint8_t checked=0;checked<3;++checked){
   const uint8_t i=next;if(++next==3)next=0;
   Slot& s=slots[i];if(!s.queued)continue;s.queued=false;
   const bool replyToPreference=i==2&&preferenceQueued;
   if(i==2)preferenceQueued=false;
   // Para responder ao novo nivel, usa a ultima fonte260 ainda recente
   // (limite1500ms de fresh). Nao renova seu timestamp nem fabrica base.
   if(now-s.at>age(i)&&!replyToPreference){++expired;continue;}
   can_frame f;if(!corrected(i,f))continue;
   controller->clearTXInterrupts(MCP2515::CANINTF_TX2IF);
   const auto result=controller->sendMessage(MCP2515::TXB2,&f);
   if(result!=MCP2515::ERROR_OK){
     const uint8_t ctrl=controller->readTxControl(MCP2515::TXB2);
     if(!(ctrl&0x20)||(ctrl&0x50)||!((ctrl&8)||(controller->getInterrupts()&MCP2515::CANINTF_TX2IF))){fault();return;}
   }
   memcpy(s.echo,f.data,f.can_dlc);s.echoDlc=f.can_dlc;s.echoAt=now;
   current=i;startedAt=now;pending=true;++sent;break;
 }
}
void menuStatus(){
 using namespace menuAuto;
 notice.print(F("MENU auto="));notice.print(allowed);
 notice.print(F(" ativo="));notice.print(running);
 notice.print(F(" falha="));notice.print(failed);
 notice.print(F(" tx="));notice.print(sent);
 notice.print(F(" ok="));notice.print(completed);
 notice.print(F(" expirados="));notice.print(expired);
 notice.print(F(" substituidos="));notice.println(superseded);
}
bool menuCommand(const char* command){
 using namespace menuAuto;
 if(!strcmp(command,"!MENUSTATUS")){menuStatus();return true;}
 if(!strcmp(command,"!MENUOFF")){
   allowed=false;if(!menuTransportStopped())fault();menuStatus();return true;
 }
 if(!strcmp(command,"!MENUON")){allowed=true;menuStatus();return true;}
 return false;
}
