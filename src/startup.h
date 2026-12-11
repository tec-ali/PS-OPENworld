#pragma once

#include <string>

// Startup diagnostics. Each step is appended to <configDir>/startup.log.
// A watchdog thread sends a system notification naming the current step if
// startup takes too long, so a hang on the console can be located.
namespace startup {

void begin();                          // start the log and the watchdog
void step(const std::string& name);    // the step that is about to run
void fail(const std::string& message); // log + notify an error
void done();                           // startup finished, stop the watchdog
bool active();                         // true until done()

// Crash breadcrumbs: the last operation is kept in <configDir>/lastop.txt.
// If the app dies in the middle of one, the next start reports it.
void crumb(const std::string& what);   // about to do <what>
void idle();                           // nothing risky running any more

} // namespace startup
