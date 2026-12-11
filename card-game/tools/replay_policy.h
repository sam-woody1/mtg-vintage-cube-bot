#pragma once

#include "game_actions.h"

// Minimal deterministic pilot for the two SQL replay fixtures.
std::optional<game_action> play_demo_action(Battle& b);
