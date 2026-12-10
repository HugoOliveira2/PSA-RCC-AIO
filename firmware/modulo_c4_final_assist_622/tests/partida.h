#pragma once
void startup(){
 forcedPower=2;init();assert(!active&&!menuRunning()&&bus.sent.empty());
 forcedPower=1;cycles(5000);assert(active&&hybrid&&menuRunning()&&!fault);
 rx(0x364,{0x20,0,0,0,0,0});cycles(20);assert((virtual350.data[4]&31)==9);
 auto before=EEPROM;
 forcedPower=0;cycles(700);assert(!active);
 forcedPower=2;cycles(800);assert(!active&&!saveOnShutdown);
 assert(!memcmp(EEPROM.bytes+984,before.bytes+984,40));
 forcedPower=1;cycles(5000);assert(active&&hybrid&&!fault&&(virtual350.data[4]&31)==9);
 forcedPower=2;rx(0xF6,{16,0,0,0,0,0,0,0});cycles(1);
 auto count=bus.sent.size();cycles(1400);assert(bus.sent.size()==count);
}
void bootfailure(){
 can_frame b={};b.can_id=0x350;b.can_dlc=7;uint8_t bytes[]={1,0,0,6,8,0x30,9};memcpy(b.data,bytes,7);assert(saveNv(b));
 bus.offline=true;setup();assert(fault);cycles(4000);assert(fault&&bus.sent.empty());
 bus.offline=false;cycles(12000);assert(!fault&&active&&hybrid&&menuRunning()&&bus.resetCount>1);
}
void recover(){
 init();request(4);rx(0x364,{0x20,0,0,0,0,0});cycles(20);
 bus.flags=MCP2515::EFLG_RX0OVR;cycles(1);assert(fault&&!active&&!menuRunning());
 auto resets=bus.resetCount;cycles(6000);
 assert(!fault&&active&&hybrid&&menuRunning()&&bus.resetCount==resets+1);
 assert((virtual350.data[4]&31)==9&&light::level==4&&gpio[5]==12);
 assert(bus.priority[0]==3&&bus.priority[1]==2&&bus.priority[2]==1);
 rx(0x364,{0,0,0,0,0,0});cycles(10);rx(0x364,{0x20,0,0,0,0,0});cycles(20);
 assert((virtual350.data[4]&31)==10);
}
void fresh(){
 init();traffic=false;bus.flags=MCP2515::EFLG_TXBO;cycles(1);
 auto count=bus.sent.size();cycles(15000);
 assert(!fault&&!active&&!menuRunning()&&bus.sent.size()==count);
 traffic=true;forcedPower=2;cycles(3000);assert(!active&&!menuRunning());
 forcedPower=1;cycles(5000);assert(active&&menuRunning()&&!fault);
}
void silentreset(){
 init();bus.lostConfiguration=true;cycles(600);assert(fault&&!active);
 cycles(6000);assert(!fault&&active&&menuRunning()&&recovery::restarts==1);
}
void interruptedwrite(){
 init();connect();host("3BB1"+std::string(360,'A'));
 assert(flowWaiting);auto count=sent(0x764);
 bus.flags=MCP2515::EFLG_RX1OVR;cycles(1);assert(fault&&!connected);
 cycles(7000);assert(active&&menuRunning()&&!fault&&sent(0x764)==count);
 Serial.output.clear();connect();assert(connected);
}
void persistent(){
 init();recurrentFaultFlags=MCP2515::EFLG_TXBO;cycles(90000);
 assert(!active&&fault&&recovery::attempts<=8&&recovery::waitMs==30000);
 recurrentFaultFlags=0;cycles(65000);assert(active&&menuRunning()&&!fault&&recovery::streak==0);
}
void sleeping(){
 init();carOn=false;cycles(4000);assert(!active&&!menuRunning());
 auto count=bus.sent.size();auto resets=bus.resetCount;
 traffic=false;cycles(65000);assert(bus.sent.size()==count&&bus.resetCount==resets);
 traffic=carOn=true;cycles(5000);assert(active&&menuRunning()&&!fault);
}
void txstall(){
 init();bus.suppressCompletion=MCP2515::CANINTF_TX0IF;
 cycles(800);assert(fault&&!active&&recovery::reason==recovery::TX);
 bus.suppressCompletion=0;cycles(6500);assert(active&&menuRunning()&&!fault);
}
void eepromfailure(){
 init();rx(0x364,{0x20,0,0,0,0,0});cycles(20);
 EEPROM.failWrites=true;carOn=false;cycles(3000);
 assert(fault&&recovery::permanent&&recovery::reason==recovery::EEPROM_ERROR);
 auto resets=bus.resetCount;cycles(65000);assert(bus.resetCount==resets&&!active);
 courtesyPin(LOW);cycles(2300);assert(gpio[5]==255);
}
void recoverywrap(){
 clockUs=(uint64_t(0xFFFFFFFFUL)-8000)*1000;init();
 bus.flags=MCP2515::EFLG_RX0OVR;cycles(1);assert(fault);
 cycles(8000);assert(!fault&&active&&menuRunning()&&recovery::restarts==1);
}
