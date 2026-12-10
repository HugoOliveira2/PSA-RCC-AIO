#pragma once
#include "src/mcp2515_local/mcp2515.h"
bool menuSetup(MCP2515* controller);
void menuPreferenceChanged();
bool menuFeed(const can_frame& frame);
void menuPoll();
bool menuCommand(const char* command);
bool menuTransportStopped();
bool menuRunning();
void menuStatus();
bool menuCanUse();
bool menuCanFault();
bool menuClimateActive();
void menuCriticalFailure();
