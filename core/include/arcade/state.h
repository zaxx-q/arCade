/* The one file for everything arCade remembers except the score history: `<data dir>/state.txt`.
 *
 * Plain text, one line per fact, and the first field of a line says who owns it:
 *
 *     arcade|1
 *     online|enabled|1
 *     identity|<token>
 *     outbox|<game>|<player>|<score>|<time>
 *     beat_dodge|slide|1
 *     arcade|end
 *
 * An OWNER is a short name ([a-z0-9_], at most ARC_STATE_OWNER_MAX characters: "online", "beat_dodge"). The
 * rules that keep the file safe to share between the hub and every game:
 *
 *  - An owner only ever replaces ITS OWN lines (arc_state_store). Every other line is copied back byte for
 *    byte, so a game never needs to know what the others keep, and a line this build does not understand
 *    (a newer build wrote it, or someone edited the file) survives.
 *  - The new lines of an owner take the place of its old ones, so the file keeps its order.
 *  - A file is written to "<path>.tmp" first and then put in place: a crash never leaves half a file. Where
 *    rename() cannot replace a file (Windows) the old file is removed first; the tmp file ends with a closing
 *    line, so a reader that finds only "<path>.tmp" (the crash fell between the two steps) still uses it.
 *  - No global state, no malloc: the file is streamed line by line, so its size is not limited by memory.
 *  - A path "" means "do not touch the disk" (smoke runs, tests): every function then fails, and the caller
 *    keeps its data in memory only.
 *
 * Files of the layout before this one (online.cfg, outbox.txt, ...) are moved in once by arc_state_import. */
#ifndef ARCADE_STATE_H
#define ARCADE_STATE_H

#include "arcade/common.h"

#define ARC_STATE_FILE "state.txt"
#define ARC_STATE_LINE_MAX 1024 /* the longest text of one line (without "owner|" and the newline) */
#define ARC_STATE_OWNER_MAX 32  /* with the final '\0' */

/* "<data_dir>/<name>": adds the slash only when the folder does not end in one ("" = the current folder).
 * The one place that joins a data folder and a file name, so no game copies it any more. */
void arc_data_path(const char *data_dir, const char *name, char *out, size_t size);
/* arc_data_path(data_dir, ARC_STATE_FILE) */
void arc_state_path(const char *data_dir, char *out, size_t size);

/* ---------------------------------------------------------------- reading */
/* Called for each line of the owner, in file order, with the text after "owner|" (no newline, no '\r').
 * The text is only valid during the call. */
typedef void (*ArcStateLineFn)(const char *text, void *user);
/* Hands every line of `owner` to fn (which may be NULL to just count). Returns how many lines there are, or
 * -1 when the file cannot be read at all (it does not exist yet, or the path is ""). Lines longer than
 * ARC_STATE_LINE_MAX are skipped. */
int arc_state_scan(const char *path, const char *owner, ArcStateLineFn fn, void *user);
/* The first line of the owner into out (a setting, a token). false = no such line or no readable file. */
bool arc_state_get(const char *path, const char *owner, char *out, size_t size);

/* ---------------------------------------------------------------- writing */
typedef struct ArcStateWriter ArcStateWriter;
/* Adds one line "owner|text". false (and the whole store fails) when text has a newline in it or is longer
 * than ARC_STATE_LINE_MAX, or the disk refuses. */
bool arc_state_put(ArcStateWriter *w, const char *text);
/* Called by arc_state_store to produce the new lines of the owner with arc_state_put (it may put none:
 * that removes the owner). Returning false cancels the store and leaves the file as it was. */
typedef bool (*ArcStateEmitFn)(ArcStateWriter *w, void *user);
/* Replaces all lines of `owner` with what emit puts; everything else stays. A file that does not exist is
 * created. false = nothing changed (bad owner or path, emit said no, the disk is full or read-only). */
bool arc_state_store(const char *path, const char *owner, ArcStateEmitFn emit, void *user);
/* arc_state_store with exactly one line. */
bool arc_state_set(const char *path, const char *owner, const char *text);

/* ---------------------------------------------------------------- the files of the old layout */
/* Moves a file of the old layout into the state file, once: every usable line of `old_file` (printable text
 * of at most ARC_STATE_LINE_MAX characters) becomes a line of `owner`, as it is. Done only when `owner` has
 * no line yet (the state file wins) and `old_file` exists. A file that exists but has nothing usable leaves
 * one empty line, so a damaged file still counts as an answer (an owner may read that as "off"). The old file
 * is removed only after the new lines have been read back and found identical. Returns true when it moved. */
bool arc_state_import(const char *path, const char *owner, const char *old_file);

#endif
