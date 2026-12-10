#include <cassert>
#include <iostream>
#include "../../src/mcp2515_local/mcp2515.cpp"
#include "../../can_filtros.h"
int main() {
  MCP2515 controller(9,1000000);
  assert(controller.reset()==MCP2515::ERROR_OK);
  assert((SPI.regs[0x21]&0x1C)==0&&(SPI.regs[0x25]&0x1C)==0);
  assert(controller.setFilterMask(MCP2515::MASK0,true,0x1FFFFFFF)==MCP2515::ERROR_OK);
  assert(SPI.regs[0x20]==0xFF&&SPI.regs[0x21]==0xE3&&SPI.regs[0x22]==0xFF&&SPI.regs[0x23]==0xFF);
  assert(controller.setFilter(MCP2515::RXF1,true,0x1FFFFFFF)==MCP2515::ERROR_OK);
  assert(SPI.regs[5]==0xEB); // EXIDE existe no filtro, nao na mascara.
  SPI.corruptReadAddress=0x20;
  assert(controller.setFilterMask(MCP2515::MASK0,false,canRx::MASK0)!=MCP2515::ERROR_OK);
  SPI.corruptReadAddress=0x00;
  assert(controller.setFilter(MCP2515::RXF0,false,canRx::FILTERS[0])!=MCP2515::ERROR_OK);
  SPI.corruptReadAddress=-1;
  assert(controller.setBitrate(CAN_125KBPS,MCP_8MHZ)==MCP2515::ERROR_OK);
  assert(controller.setFilterMask(MCP2515::MASK0,false,canRx::MASK0)==MCP2515::ERROR_OK);
  assert(controller.setFilterMask(MCP2515::MASK1,false,canRx::MASK1)==MCP2515::ERROR_OK);
  const uint8_t addresses[]={0,4,8,0x10,0x14,0x18};
  auto decode=[](uint8_t a){return uint16_t((SPI.regs[a]<<3)|(SPI.regs[a+1]>>5));};
  for(uint8_t i=0;i<6;++i) {
    assert(controller.setFilter(MCP2515::RXF(i),false,canRx::FILTERS[i])==MCP2515::ERROR_OK);
    assert(decode(addresses[i])==canRx::FILTERS[i]);
    assert(SPI.regs[addresses[i]+2]==0&&SPI.regs[addresses[i]+3]==0);
  }
  assert(decode(0x20)==0x7BF&&decode(0x24)==0x3CA);
  assert(SPI.regs[0x22]==0&&SPI.regs[0x23]==0&&SPI.regs[0x26]==0&&SPI.regs[0x27]==0);
  unsigned admitted=0;
  for(unsigned id=0;id<=0x7FF;++id) {
    bool allow=false;
    for(uint8_t i=0;i<6;++i) {
      const auto mask=decode(i<2?0x20:0x24);
      allow|=(id&mask)==(decode(addresses[i])&mask);
    }
    admitted+=allow;
    if(id==0xB6||id==0xF6||id==0x128||id==0x15B||id==0x168||id==0x227||
       id==0x260||id==0x350||id==0x361||id==0x364||id==0x664)assert(allow);
  }
  assert(admitted==132);
  assert(controller.setNormalOneShotMode()==MCP2515::ERROR_OK);
  assert(SPI.regs[0x0F]==8 && SPI.regs[0x0E]==0);
  assert(controller.setNormalMode()==MCP2515::ERROR_OK);
  SPI.regs[0x30]=0xA8;SPI.regs[0x40]=0x79;SPI.regs[0x50]=0x7D;
  assert(controller.setTxPriority(MCP2515::TXB0,3)==MCP2515::ERROR_OK);
  assert(controller.setTxPriority(MCP2515::TXB1,0)==MCP2515::ERROR_OK);
  assert(controller.setTxPriority(MCP2515::TXB2,2)==MCP2515::ERROR_OK);
  assert(controller.readTxControl(MCP2515::TXB0)==0xAB);
  assert(controller.readTxControl(MCP2515::TXB1)==0x78);
  assert(controller.readTxControl(MCP2515::TXB2)==0x7E);
  assert(controller.setTxPriority(MCP2515::TXB0,4)!=MCP2515::ERROR_OK);
  SPI.regs[0x30]=8;SPI.regs[0x40]=8;SPI.regs[0x50]=10;SPI.regs[0x2C]=0x1C;
  assert(controller.abortTxBuffer(MCP2515::TXB1)==MCP2515::ERROR_OK);
  assert(SPI.regs[0x30]==8 && SPI.regs[0x40]==0 && SPI.regs[0x2C]==0x14);
  assert(controller.abortTxBuffer(MCP2515::TXB2)==MCP2515::ERROR_OK);
  assert(SPI.regs[0x30]==8&&SPI.regs[0x40]==0&&SPI.regs[0x50]==2&&SPI.regs[0x2C]==0x04);
  assert(SPI.regs[0x0F]==0 && SPI.regs[0x0E]==0);
  controller.clearTXInterrupts(MCP2515::CANINTF_TX0IF);
  assert(SPI.regs[0x2C]==0);
  assert(controller.setListenOnlyMode()==MCP2515::ERROR_OK);
  assert(SPI.regs[0x0E]==0x60);
  assert(controller.configurationHealthy());
  SPI.regs[0x29]^=1;assert(!controller.configurationHealthy());SPI.regs[0x29]^=1;
  SPI.regs[0x0E]=0x80;assert(!controller.configurationHealthy());SPI.regs[0x0E]=0x60;
  SPI.regs[0x0F]=0;assert(!controller.configurationHealthy());SPI.regs[0x0F]=0x60;
  assert(controller.configurationHealthy());
  nowMs=0xFFFFFFFDUL;assert(controller.setNormalMode()==MCP2515::ERROR_OK);
  SPI.acceptMode=false;assert(controller.setListenOnlyMode()!=MCP2515::ERROR_OK);
  SPI.acceptMode=true;assert(controller.setListenOnlyMode()==MCP2515::ERROR_OK);
  std::cout<<"PASS: driver real filtros132/2048 incluindo664, prioridades e abortos preservamTX0\n";
}
