/* The pieces of the front-end that the dodge mode and the catch mode share: song select screen (with the
 * Dodge/Catch switch), music playback and the drawing of the playfield. They are IMPLEMENTED in
 * beat_dodge_game.c and used by beat_catch_game.c (the catch mode's run loop) through this header, which
 * therefore holds no raylib types. */
#ifndef BEAT_DODGE_UI_H
#define BEAT_DODGE_UI_H

#include <stdbool.h>

#include "arcade/game.h"
#include "beat_dodge_logic.h"

/* How the playfield looks: dodge mode has solid obstacles and a triangle, catch mode has hollow rings and a
 * cup. */
typedef enum bd_UiStyle { BD_UI_DODGE, BD_UI_CATCH } bd_UiStyle;

/* Runs the song select screen (the menu must be bd_menu_init'ed by the caller and keeps its selection, mode
 * and slide control, between calls). The player switches the mode with the big DODGE / CATCH buttons (click,
 * or the M key) and slide control with the SLIDE CONTROL switch (click, or the C key); a change is saved at
 * once in the data folder (bd_controls_save; never in a headless run). Returns true when a song and chart
 * were chosen (menu->kind, menu->song, menu->chart), false when the player backs out or closes the window. */
bool bd_ui_select_song(const GameContext *ctx, const char *title, bd_Menu *menu, const bd_SongList *list);

/* Plays one song in catch mode (beat_catch_game.c). `slide` = slide control (bd_run_set_slide: the mouse or
 * finger moves the cup, no click, and a phone gets no arrow buttons). Returns the score of the run like a
 * GameDef play(). */
GameResult bd_ui_play_catch(const GameContext *ctx, const bd_Song *song, int chart, bool slide);

/* Tells the hub which high-score table the run belongs to (ctx->board = "<Mode> / <song> / <difficulty>",
 * see bd_board_name), so every mode, song and difficulty keeps its own scores. Both run loops call it when
 * the run ends; it does nothing when nobody listens (ctx->board == NULL: smoke runs). */
void bd_ui_report_board(const GameContext *ctx, const bd_Run *run);

/* Smoke runs have no input: draws the select screen for a moment and writes <screenshot>_select.png. */
void bd_ui_preview_select(const GameContext *ctx, const char *title, bd_ChartKind kind,
                          const bd_SongList *list);

/* The saved slide control of this player's device: false when nothing is saved and in headless runs (they
 * never read the disk). Same for the saving. */
bool bd_ui_slide_load(const GameContext *ctx);
void bd_ui_slide_save(const GameContext *ctx, bool slide);

/* Music: the song's melody and drums rendered by the synth and played from memory. Only one song plays at a
 * time. start returns false when there is no audio device or no melody (then the caller may use a metronome).
 */
bool bd_ui_music_start(const bd_Run *run);
/* Feeds the stream; returns the song position in seconds, or -1 while there is no music or it has just begun.
 */
float bd_ui_music_time(void);
void bd_ui_music_stop(void);

/* Horizontal centre of a lane (for effects drawn by the game itself). */
float bd_ui_lane_x(int lanes, int lane);

/* Draws the playfield: backdrop, lanes with the beat pulse, the beads and ribbons still on their way and the
 * player (at run->lane_pos, so it glides under slide control). `pop` (0..1, 0 = nothing) draws a ring that
 * fades at the player line in lane `pop_lane`: Beat Catch uses it when a bead is caught. Heads-up display and
 * game specific effects are drawn by the caller. */
void bd_ui_draw_field(const bd_Run *run, bd_UiStyle style, float t, int pop_lane, float pop);

/* One line under the song title card at the start of a run that uses slide control ("slide the mouse or a
 * finger to move"); nothing for the standard controls or once the card is gone. */
void bd_ui_draw_slide_hint(const bd_Run *run);

#endif
