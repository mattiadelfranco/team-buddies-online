// game_exit.h - the codes the game ends with when the launcher has to tell the player why. The game shows no box of its own
// for these: it may run unseen, and the launcher knows what to propose.
#pragma once

enum GameExit {
    EXIT_NO_GRAPHICS = 40,   // nothing this PC has can draw the game: no Direct3D 12 or Vulkan, or no renderer or window with them
    EXIT_GRAPHICS_LOST = 41, // the game was drawing and can no longer: the graphics card went away, or refuses every frame
};
