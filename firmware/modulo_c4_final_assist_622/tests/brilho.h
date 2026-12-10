#pragma once
void lowcurve(){
 const uint8_t expected[]={0,1,2,4,12,24,48};
 init();
 for(uint8_t i=0;i<7;++i){request(i);cycles(2300);assert(light::level==i&&gpio[5]==expected[i]);}
 courtesyPin(LOW);cycles(2300);assert(gpio[5]==255);
 courtesyPin(HIGH);cycles(2400);assert(gpio[5]==48);
}
void rapid(){
 init();host("!MONON");Serial.output.clear();const auto before=light::acceptedRequests;
 for(int i=0;i<20;++i)rx(0x15B,{4,uint8_t(((i%7)<<3)|4),0,0,0,0,0,2});
 cycles(30);assert(light::level==5&&light::acceptedRequests==before+20&&!fault);
 cycles(2500);assert(light::level==5&&gpio[5]==24);
 for(int i=0;i<90;++i){request(i%7,false);cycles(5);}
 request(0);cycles(2300);assert(light::level==0&&gpio[5]==0);
 request(6);cycles(2300);assert(light::level==6&&gpio[5]==48);
 auto invalid=light::rejectedRequests;
 rx(0x15B,{4,0,0,0,0,0,0,0});rx(0x15B,{4,0x3C,1,0,0,0,0,0});rx(0x15B,{4,0x0C,1});cycles(100);
 assert(light::level==6&&light::rejectedRequests==invalid+3);
 assert(Serial.output.find("REQ15B ms=")!=std::string::npos&&Serial.output.find("valido=0 aplicado=6")!=std::string::npos);
 assert(Serial.output.find("RX15B total=")!=std::string::npos);
}
void trace(){
 init();host("!MONON");Serial.output.clear();
 Serial.capacity=0;for(int i=0;i<20;++i)request(i%7);
 assert(light::level==5&&light::eventDrops>0&&active&&menuRunning()&&!fault);
 Serial.capacity=64;cycles(1500);assert(light::eventCount==0&&light::level==5);
 host("V");Serial.output.clear();request(2);cycles(2100);
 assert(Serial.output.empty()&&light::level==2&&gpio[5]==2);
}
void feedback(){
 init();
 for(auto& s:menuAuto::slots)s.queued=false;
 menuAuto::pending=false;bus.clearTXInterrupts();
 auto sourceFrame=menuAuto::slots[2].source;
 // Nova preferencia sem outro260 da BSI: resposta usa a fonte ja conhecida.
 light::setPreference(2,true,"TEST");menuAuto::next=2;
 const auto count=sent(0x260);menuPoll();
 assert(sent(0x260)==count+1&&((bus.sent.back().data[1]>>3)&7)==2);
 assert(bus.sent.back().data[0]==sourceFrame.data[0]&&bus.sent.back().data[6]==sourceFrame.data[6]);
 // TX2 antiga atrasada e substituida, sem abortar TX0/TX1.
 bus.clearTXInterrupts();bus.suppressCompletion=MCP2515::CANINTF_TX2IF;
 auto aborts=bus.aborts.size();
 light::setPreference(5,true,"TEST");menuAuto::next=2;menuPoll();
 assert(bus.aborts.size()==aborts+1&&bus.lastAbort==MCP2515::TXB2);
 assert(((bus.sent.back().data[1]>>3)&7)==5&&menuAuto::superseded>0&&!fault);
 bus.suppressCompletion=0;bus.interrupts|=MCP2515::CANINTF_TX2IF;cycles(2300);
 assert(light::level==5&&gpio[5]==24&&active&&menuRunning());
}
