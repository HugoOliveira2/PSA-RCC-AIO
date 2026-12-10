#pragma once
#include "src/mcp2515_local/mcp2515.h"
void diagnosticSetup();
void diagnosticPoll();
void diagnosticFeed(const can_frame &frame);
void diagnosticInvalidate();
void climateStatus();
bool sharedTransportReady();
bool sharedAcquire();
void sharedRelease();
void sharedAbortDiagnostic();

bool diagnosticActive();
