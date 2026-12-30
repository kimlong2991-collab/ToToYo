#pragma once

namespace totoyo {

// Looks for tools that change a running game: 1 a debugger holds it, 2 a tool that hooks functions is in it, 4 a tool for
// cheats is in it. It only reads what Android tells every app about itself. The work is done by a thread of its own.
void startGuard();
int guardBits();

}  // namespace totoyo
