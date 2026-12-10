#include <cassert>
#include <iostream>
#include <algorithm>
#include "../iluminacao.cpp"
#include "../menu_experimento.cpp"
#include "../diagnostico.cpp"
#include "../supervisao.cpp"
#include "../../.build/modulo_c4_final_assist_622/sketch/modulo_c4_final_assist_622.ino.cpp"

bool traffic=true,carOn=true,positionLamp=true,source=true;
uint8_t forcedPower=255,recurrentFaultFlags=0;
uint8_t driverByte=6,defogByte=4;
void rx(uint16_t id,std::initializer_list<uint8_t> bytes){
 can_frame f={};f.can_id=id;f.can_dlc=(uint8_t)bytes.size();int i=0;
 for(auto b:bytes)f.data[i++]=b;bus.input.push_back(f);
}
void cycles(int count=100){
 for(int i=0;i<count;++i){
  if(traffic){
   if(clockUs%20000==0)rx(0xB6,{0,0,0,0,0,0,0,0});
   if(clockUs%200000==0)rx(0x168,{0xA1,0x52,0x39,0xE4,0x95,0x16,0x8B,0x78});
   if(clockUs%500000==0){
    rx(0xF6,{uint8_t((forcedPower==255?(carOn?1:0):forcedPower)<<3),0,0,0,0,0,0,0});
    rx(0x128,{uint8_t(positionLamp?0x80:0),0,0,0,0,0,0,0});
    if(source)rx(0x350,{1,0,0,driverByte,8,0x30,9,0});
    rx(0x227,{0,defogByte});rx(0x361,{0xA9,0x20,0x68,0,0,0});
    rx(0x260,{0x84,0x37,0x85,0xDC,0x90,0x40,0});
   }
  }
  bus.flags|=recurrentFaultFlags;
  loop();clockUs+=1000;
 }
}
void host(const std::string& text){for(char c:text+"\n")Serial.input.push_back(c);cycles(100);}
void request(uint8_t level,bool on=true,bool valid=true){
 rx(0x15B,{4,uint8_t((level<<3)|(valid?4:0)),uint8_t(on?0x85:0x84),0xDC,0x90,0x40,0,2});cycles(10);
}
void courtesyPin(int next){if(gpio[3]!=next){gpio[3]=next;assert(pinInterrupt[3]);pinInterrupt[3]();}}
size_t sent(uint16_t id){return std::count_if(bus.sent.begin(),bus.sent.end(),[id](const can_frame& f){return f.can_id==id;});}
void init(bool base=true){
 assert(mcpInstances==1);
 if(base){can_frame b={};b.can_id=0x350;b.can_dlc=7;uint8_t bytes[]={1,0,0,6,8,0x30,9};memcpy(b.data,bytes,7);assert(saveNv(b));}
 setup();assert(gpio[5]==0&&bus.resetCount==1&&bus.bitrate==CAN_125KBPS);
 cycles(5000);assert(Serial.output.empty());
}
void connect(){host("V");assert(Serial.output=="2.0\n");Serial.output.clear();
 auto resets=bus.resetCount;host(">764:664");assert(connected&&!failed&&bus.resetCount==resets);
 assert(Serial.output=="OK\n");Serial.output.clear();host("S");assert(Serial.output=="OK\n");Serial.output.clear();}

void integration(){
 init();assert(active&&hybrid&&menuRunning()&&!fault&&gpio[4]==LOW);
 rx(0x364,{0x20,0,0,0,0,0});cycles(20);assert((virtual350.data[4]&31)==9);
 rx(0x364,{0x20,0,0,0,0,0});cycles(20);assert((virtual350.data[4]&31)==9);
 driverByte=0x80;cycles(600);assert(acMaxActive&&!(virtual350.data[4]&31));
 driverByte=6;cycles(600);assert(!acMaxActive&&(virtual350.data[4]&31)==9);
 gpio[2]=LOW;cycles(50);assert(defogQueued||defogPulse||defogAwaiting);
 gpio[2]=HIGH;cycles(600);defogByte=0;cycles(600);assert(!defogAwaiting&&gpio[4]==HIGH);
 cycles(70000);assert(menuRunning()&&active&&!fault&&Serial.output.empty());
 assert(sent(0x361)>100&&sent(0x168)>100&&sent(0x350)>100);
 for(const auto& f:bus.sent){
  if(f.can_id==0x361){assert(f.can_dlc==6&&f.data[0]==0xAD&&f.data[1]==0x20);}
  if(f.can_id==0x168){assert(f.data[6]==0xCB&&f.data[0]==0xA1&&f.data[7]==0x78);}
 }
 assert(bus.priority[0]==3&&bus.priority[1]==2&&bus.priority[2]==1);
}
void levels(){
 init();auto nv=EEPROM;
 for(uint8_t level=0;level<=6;++level){request(level);cycles(2300);assert(light::level==level&&gpio[5]==cfg::LEVEL_DUTY[level]);}
 request(0,true);cycles(2300);assert(gpio[5]==0&&!light::ambientOn);
 auto minState=std::find_if(bus.sent.rbegin(),bus.sent.rend(),[](const can_frame& f){return f.can_id==0x260;});
 assert(minState!=bus.sent.rend()&&((minState->data[1]>>3)&7)==0&&(minState->data[2]&1));
 request(3,false);cycles(2300);assert(gpio[5]==4&&light::ambientOn);
 request(3,true);cycles(100);assert(gpio[5]==4);
 request(7);request(1,true,false);cycles(100);assert(light::level==3);
 courtesyPin(LOW);cycles(2100);assert(gpio[5]==255);
 request(0);cycles(2300);assert(gpio[5]==255);
 courtesyPin(HIGH);cycles(2400);assert(gpio[5]==0);
 request(4,false);cycles(2300);assert(gpio[5]==12);
 positionLamp=false;cycles(2700);assert(gpio[5]==0);
 positionLamp=true;cycles(2700);assert(gpio[5]==12);
 assert(!memcmp(EEPROM.bytes+984,nv.bytes+984,40));
 light::level=0;light::ambientOn=false;light::preferenceKnown=false;light::loadPreferences();
 assert(light::level==4&&light::ambientOn);
}
void standalone(){
 traffic=false;init(false);assert(!active&&!menuRunning());
 courtesyPin(LOW);cycles(1000);assert(gpio[5]>=126&&gpio[5]<=128);
 cycles(1100);assert(gpio[5]==255);courtesyPin(HIGH);cycles(2400);assert(gpio[5]==0);
 for(int i=0;i<180;++i){courtesyPin(LOW);cycles(6);courtesyPin(HIGH);cycles(7);assert(light::target==255);}
 cycles(2400);assert(gpio[5]==0);
}
void diagnostic(){
 init();connect();host("1081");rx(0x664,{2,0x50,0x81});cycles();assert(Serial.output=="5081\n");Serial.output.clear();
 host(":D91C:83:C0");rx(0x664,{2,0x50,0xC0});cycles(10);
 rx(0x664,{6,0x67,0x83,0x12,0x34,0x56,0x78});cycles(10);
 auto key=std::find_if(bus.sent.rbegin(),bus.sent.rend(),[](const can_frame& f){return f.can_id==0x764;});
 assert(key!=bus.sent.rend()&&key->data[1]==0x27&&key->data[2]==0x84&&key->data[3]==0x57&&key->data[4]==0xF6&&key->data[5]==0x1D&&key->data[6]==0x6F);
 rx(0x664,{2,0x67,0x84});cycles();assert(Serial.output=="6784\n");Serial.output.clear();
 host("KK");assert(Serial.output=="OK\n");Serial.output.clear();host("S");Serial.output.clear();
 const auto climate=sent(0x350),menus=sent(0x361);
 host("21B1");uint8_t payload[182]={0x61,0xB1};for(int i=2;i<182;++i)payload[i]=uint8_t(i);
 can_frame f={};f.can_id=0x664;f.can_dlc=8;f.data[0]=0x10;f.data[1]=182;memcpy(f.data+2,payload,6);bus.input.push_back(f);cycles(10);
 uint8_t seq=1;for(int p=6;p<182;p+=7){f={};f.can_id=0x664;int take=std::min(7,182-p);f.can_dlc=take+1;f.data[0]=0x20|seq;seq=(seq+1)&15;memcpy(f.data+1,payload+p,take);bus.input.push_back(f);cycles(25);}
 cycles();std::string expected;const char* hex="0123456789ABCDEF";for(auto b:payload){expected+=hex[b>>4];expected+=hex[b&15];}
 assert(Serial.output==expected+"\n"&&sent(0x350)>climate&&sent(0x361)>menus&&!fault);Serial.output.clear();
 host("1081");rx(0x664,{3,0x7F,0x10,0x78});rx(0x664,{2,0x50,0x81});cycles();assert(Serial.output=="7F1078\n5081\n");Serial.output.clear();
 std::string encoded;for(int i=0;i<180;++i){encoded+=hex[(i>>4)&15];encoded+=hex[i&15];}
 auto begin=bus.sent.size();host("3BB1"+encoded);rx(0x664,{0x30,0,5});cycles(400);
 std::vector<uint8_t> written;for(size_t i=begin;i<bus.sent.size();++i){const auto& t=bus.sent[i];if(t.can_id!=0x764)continue;if((t.data[0]>>4)==1)written.insert(written.end(),t.data+2,t.data+8);else if((t.data[0]>>4)==2)written.insert(written.end(),t.data+1,t.data+t.can_dlc);}
 assert(written.size()==182&&written[0]==0x3B&&written[1]==0xB1);
 for(int i=0;i<180;++i)assert(written[i+2]==uint8_t(i));
 rx(0x664,{2,0x7B,0xB1});cycles();assert(Serial.output=="7BB1\n");Serial.output.clear();
 auto before=sent(0x764);host("3BB2"+std::string(360,'A'));assert(sent(0x764)==before&&Serial.output=="7F0000\n");Serial.output.clear();
 host("3BB1"+std::string(359,'A')+"Z");assert(sent(0x764)==before&&Serial.output=="7F0000\n");Serial.output.clear();
 auto configs=bus.configCount;bus.suppressCompletion=8;host("1081");cycles(200);
 assert(failed&&!connected&&!fault&&active&&menuRunning()&&bus.lastAbort==MCP2515::TXB1&&bus.configCount==configs);
 bus.suppressCompletion=0;assert(Serial.output=="7F0000\n");Serial.output.clear();
 host(">764:664");assert(!failed&&connected);
}
void filters(){
 init();uint16_t needed[]={0xB6,0xF6,0x128,0x15B,0x168,0x227,0x260,0x350,0x361,0x364,0x664};
 for(auto id:needed)assert(bus.accepts(id));int n=0;for(int i=0;i<2048;++i)n+=bus.accepts(i);assert(n<256);
 std::cout<<"IDs permitidos="<<n<<"\n";
}
void shutdown(){
 init();request(4);cycles(2300);connect();host("21B1");carOn=false;cycles(600);
 assert(!active&&!connected&&!menuRunning());cycles(2300);assert(gpio[5]==0);
 carOn=true;cycles(5000);assert(active&&menuRunning()&&!fault);
 bus.flags=MCP2515::EFLG_RX0OVR;cycles(20);assert(fault&&!active&&!menuRunning());
 courtesyPin(LOW);cycles(2100);assert(gpio[5]==255);
}
void quiet(){
 init();host("!MONON");host("!STATUS");cycles(1000);assert(Serial.output.find("CLIMA base=1")!=std::string::npos);
 Serial.output.clear();host("V");assert(Serial.output=="2.0\n");Serial.output.clear();cycles(4000);assert(Serial.output.empty());
 host("!AMBLEVEL 0");cycles(2200);assert(gpio[5]==0);host("!AMBLEVEL 6");cycles(2200);assert(gpio[5]==48);
}
void transport(){
 init();connect();host("21B2");
 uint8_t payload[256]={0x61,0xB2};for(int i=2;i<256;++i)payload[i]=uint8_t(i^0xA5);
 can_frame f={};f.can_id=0x664;f.can_dlc=8;f.data[0]=0x11;f.data[1]=0;memcpy(f.data+2,payload,6);
 bus.input.push_back(f);cycles(10);uint8_t seq=1;
 Serial.capacity=0;
 for(int p=6;p<256;p+=7){f={};f.can_id=0x664;int take=std::min(7,256-p);f.can_dlc=take+1;f.data[0]=0x20|seq;seq=(seq+1)&15;memcpy(f.data+1,payload+p,take);bus.input.push_back(f);cycles(8);}
 assert(outputActive&&Serial.output.empty());
 for(char c:std::string("V\n"))Serial.input.push_back(c);
 const auto climate=sent(0x350);cycles(600);assert(Serial.output.empty()&&outputActive&&sent(0x350)>climate&&!fault);
 Serial.capacity=64;cycles(300);std::string expected;const char* h="0123456789ABCDEF";
 for(auto b:payload){expected+=h[b>>4];expected+=h[b&15];}
 assert(Serial.output==expected+"\n2.0\n");Serial.output.clear();
 // Comprimento acima do limite nao escreve alem do buffer.
 host("21B1");rx(0x664,{0x11,1,0x61,0xB1,0,0,0,0});cycles();assert(failed&&Serial.output=="7F0000\n");Serial.output.clear();
 host(">764:664");Serial.output.clear();host("21B1");rx(0x664,{0x10,8,0x61,0xB1,0,0,0,0});cycles(10);
 rx(0x664,{0x22,0,0});cycles();assert(failed&&Serial.output=="7F0000\n");
 assert(active&&menuRunning()&&!fault);
}
void wrap(){
 clockUs=(uint64_t(0xFFFFFFFFUL)-2000)*1000;init();cycles(70000);
 assert(active&&menuRunning()&&!fault);request(0);cycles(2300);assert(gpio[5]==0);
 request(6,false);cycles(2300);assert(gpio[5]==48);
}
#include "partida.h"
#include "brilho.h"
int main(int argc,char** argv){
 assert(argc==2);std::string c=argv[1];
 if(c=="integration")integration();else if(c=="levels")levels();else if(c=="standalone")standalone();
 else if(c=="diagnostic")diagnostic();else if(c=="filters")filters();else if(c=="shutdown")shutdown();else if(c=="quiet")quiet();else if(c=="transport")transport();else if(c=="wrap")wrap();
 else if(c=="startup")startup();else if(c=="bootfailure")bootfailure();else if(c=="recover")recover();
 else if(c=="fresh")fresh();else if(c=="silentreset")silentreset();else if(c=="interruptedwrite")interruptedwrite();
 else if(c=="persistent")persistent();else if(c=="sleeping")sleeping();else if(c=="txstall")txstall();
 else if(c=="eepromfailure")eepromfailure();else if(c=="recoverywrap")recoverywrap();
 else if(c=="lowcurve")lowcurve();else if(c=="rapid")rapid();else if(c=="trace")trace();else if(c=="feedback")feedback();else return 2;
 std::cout<<"PASS "<<c<<"\n";
}
