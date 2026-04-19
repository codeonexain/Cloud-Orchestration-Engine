#include "logger.h"
#include <iostream>
#include <mutex>
static std::mutex log_mutex;
void log_message(const std::string& msg) {
	std::lock_guard<std::mutex> lock(log_mutex);
	std::cout << msg << std::endl;
}
