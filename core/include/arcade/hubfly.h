/* The hub's "fly the city" state: one tap on the bare background hides the menu and hands the camera to the
 * player; Esc (a phone's Back) gives the menu back. Pure C99: no raylib in this file.
 *
 * The state is small, but it has two traps that a phone walked into. The finger that taps Back is the very
 * press that raylib reports as "a press on the background" in the frame the menu comes back (the footer's tap
 * zones are not registered while the menu is hidden), so the menu was hidden again at once: it showed for one
 * frame and vanished. A press that gave the menu back is therefore locked out until it lifts. And the press
 * that hid the menu is not yet a flight control: the click only counts once it moves away or lifts.
 */
#ifndef ARCADE_HUBFLY_H
#define ARCADE_HUBFLY_H

#include "arcade/common.h"

typedef struct HubFly {
    bool flying;  /* the menu is hidden and the player holds the camera */
    bool starter; /* the press that hid the menu is still down and has not moved away: not the player's yet */
    bool locked;  /* a pointer is down that gave the menu back: it must not hide it again */
    float x, y;   /* where the starting press landed */
} HubFly;

void hubfly_init(HubFly *f);

/* One frame of the menu. `pressed`: the pointer went down this frame. `down`: it is down now. `background`:
 * it is over bare background (not the list, a button, a tap zone, and the city is the backdrop). True on the
 * frame the menu starts hiding. Call it every frame: it also frees the lock when the pointer lifts. */
bool hubfly_menu_frame(HubFly *f, bool pressed, bool down, bool background, float x, float y);

/* One frame of the flight, before the input goes to the camera: `fire` is the pointer down for the game, at
 * (x, y). True when that is still the click that hid the menu, and must be dropped (it is not a look-drag
 * yet); false once it has moved more than `slop` away, or lifted. */
bool hubfly_flight_frame(HubFly *f, bool fire, float x, float y, float slop);

/* The menu comes back (Esc, Back). `down`: a pointer is down right now: that press is the one that asked for
 * it, so it is locked out until it lifts. */
void hubfly_leave(HubFly *f, bool down);

#endif /* ARCADE_HUBFLY_H */
