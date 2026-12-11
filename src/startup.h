#pragma once

#include <string>

// Startup diagnostics. Each step is appended to <configDir>/startup.log.
// A watchdog thread sends a system notification naming the current step if
// startup takes too long, so a hang on the console can be located.
namespace startup {

void begin();                          // start the log and the watchdog
void step(const std::string& name);    // the step that is about to run
void fail(const std::string& message); // log + notify an error
void done();
bool active();                         // true until done()                           // startup finished, stop the watchdog

} // namespace startup
