/* The hub's "fly the city" state (see arcade/hubfly.h). */
#include "arcade/hubfly.h"

void hubfly_init(HubFly *f) {
    f->flying = false;
    f->starter = false;
    f->locked = false;
    f->x = f->y = 0.0f;
}

bool hubfly_menu_frame(HubFly *f, bool pressed, bool down, bool background, float x, float y) {
    if (!down)
        f->locked = false;
    if (f->flying || f->locked || !pressed || !background)
        return false;
    f->flying = true;
    f->starter = true;
    f->x = x;
    f->y = y;
    return true;
}

bool hubfly_flight_frame(HubFly *f, bool fire, float x, float y, float slop) {
    if (!f->starter)
        return false;
    float dx = x - f->x, dy = y - f->y;
    if (fire && dx * dx + dy * dy < slop * slop)
        return true;
    f->starter = false;
    return false;
}

void hubfly_leave(HubFly *f, bool down) {
    f->flying = false;
    f->starter = false;
    f->locked = down;
}
