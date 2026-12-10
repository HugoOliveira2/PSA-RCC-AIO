#pragma once
#include "src/mcp2515_local/mcp2515.h"
void lightingSetup();
void lightingFeed(const can_frame &frame);
void lightingPoll(bool healthy);
void lightingCanLost();
void lightingStatus();
void lightingCompactStatus();
void lightingRxStatus();
bool lightingCommand(const char* command);
void lightingSilence();
void climateStatus();

bool lightingPreference(uint8_t &level, bool &on);
