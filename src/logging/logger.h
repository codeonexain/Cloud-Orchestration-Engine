#pragma once
#include <string>
#include "../../include/log_queue.h"
#include <thread>
void init_logger();
void shutdown_logger();
#include "../../include/event.h"
void log_message(const std::string& msg);
void log_event_t(const event_t* ev);
// Unified C-style logging interface for C
extern "C" void log_event(const char* msg);
