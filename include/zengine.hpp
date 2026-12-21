#pragma once

// Everything a game includes: its states, the screen's components, drawing, input, sound, time,
// luck, and ZEN_GAME. A test of a game includes <zengine/rehearsal.hpp> as well.

#include <zengine/game_state.hpp>
#include <zengine/live.hpp>
#include <zengine/stage.hpp>
#include <zengine/timer.hpp>
#include <zengine/types.hpp>
#include <zengine/ui/components.hpp>
#include <zengine/words.hpp>

#if defined(ZENGINE_AS_WEAVE)
#include <zen/kernel/export.hpp>
#endif
