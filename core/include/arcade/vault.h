/* The hub's "vault": a stone basin (the tub) built into the falling-sand backdrop. Fill it up (sand, water,
 * or both) and it opens its drain, empties, and closes again, so it can be filled once more. The hub
 * celebrates every fill (fireworks and a message, see app/backdrop.c and docs/DEFERRED.md). It used to unlock
 * the games of deferred/; now that every game is on the menu it is just a toy that answers back. Pure C on
 * top of core/sandbox, so the rules are unit-tested without a window. */
#ifndef ARCADE_VAULT_H
#define ARCADE_VAULT_H

#include "arcade/sandbox.h"

#define VAULT_OPEN_SHARE 0.90f /* share of the interior that must be filled for the vault to open */
#define VAULT_REARM_TICKS 420  /* an open vault drains for this long (7 s at 60 Hz), then it closes again */

typedef struct Vault {
    int x, y, w, h; /* interior rectangle in sandbox cells; walls and floor are built around it */
    bool open;      /* from the tick it was full enough until it closes again */
    int open_ticks; /* ticks since it opened (counts only while open) */
    int fills;      /* how many times it has been filled; vault_open_now() does not count */
} Vault;

/* Clears the interior and builds the stone walls + floor around it. The floor has a 2-cell plug in the middle
 * that vault_open_now() removes. The vault starts closed. */
void vault_build(Sandbox *sb, Vault *v, int x, int y, int w, int h);

/* Is the sandbox cell (cx, cy) inside the interior? */
bool vault_contains(const Vault *v, int cx, int cy);

/* 0..1: how close the vault is to opening (1 = full enough). Stays 1 only while it is still full. */
float vault_progress(const Sandbox *sb, const Vault *v);

/* Call once per simulation tick. Opens the vault when it is full enough (and counts the fill); returns true
 * only on that tick. An open vault closes again by itself VAULT_REARM_TICKS later (vault_close). */
bool vault_update(Sandbox *sb, Vault *v);

/* Opens the vault right away (removes the floor plug so the contents drain out). Not counted as a fill. */
void vault_open_now(Sandbox *sb, Vault *v);

/* Sweeps what is left inside, puts the floor plug back and closes the vault: it can be filled again. */
void vault_close(Sandbox *sb, Vault *v);

#endif
