#include "arcade/state.h"

#include <stdio.h>
#include <string.h>

#include "arcade/str.h"

#define RESERVED_OWNER "arcade" /* the opening and the closing line belong to this file format itself */
#define HEADER_TEXT "1"
#define TRAILER_TEXT "end"
#define PATH_LIMIT 600
/* One line is read into LINE_CAP characters: the owner, a '|', the text, and a '\r' that is not text. */
#define LINE_CAP (ARC_STATE_OWNER_MAX + ARC_STATE_LINE_MAX + 4)

struct ArcStateWriter {
    FILE *fp;
    const char *owner;
    int lines;
    bool failed;
};

/* ---------------------------------------------------------------- paths */
void arc_data_path(const char *data_dir, const char *name, char *out, size_t size) {
    size_t n = data_dir != NULL ? strlen(data_dir) : 0;
    bool slash = n > 0 && data_dir[n - 1] != '/' && data_dir[n - 1] != '\\';
    snprintf(out, size, "%s%s%s", data_dir != NULL ? data_dir : "", slash ? "/" : "", name);
}

void arc_state_path(const char *data_dir, char *out, size_t size) {
    arc_data_path(data_dir, ARC_STATE_FILE, out, size);
}

/* ---------------------------------------------------------------- lines */
/* [a-z0-9_]+, short, and not the name the file format keeps for itself. */
static bool owner_ok(const char *owner) {
    if (owner == NULL || owner[0] == '\0' || strlen(owner) >= ARC_STATE_OWNER_MAX ||
        strcmp(owner, RESERVED_OWNER) == 0)
        return false;
    for (const char *p = owner; *p != '\0'; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '_'))
            return false;
    return true;
}

/* Reads one line (any bytes, so a NUL or binary rubbish cannot confuse it) into buf: at most cap-1 characters
 * and the '\0'; the newline is not stored. *len is what was stored. *more is true when the line goes on
 * after cap-1 characters. Returns false at the end of the file. */
static bool read_line(FILE *fp, char *buf, size_t cap, size_t *len, bool *more) {
    size_t n = 0;
    int c = fgetc(fp);
    if (c == EOF)
        return false;
    *more = false;
    while (c != EOF && c != '\n') {
        if (n + 1 >= cap) {
            *more = true;
            ungetc(c, fp); /* the first character of what is left */
            break;
        }
        buf[n++] = (char)c;
        c = fgetc(fp);
    }
    buf[n] = '\0';
    *len = n;
    return true;
}

static void skip_rest_of_line(FILE *fp, FILE *copy_to) {
    int c;
    while ((c = fgetc(fp)) != EOF && c != '\n')
        if (copy_to != NULL)
            fputc(c, copy_to);
}

/* The text after "owner|" when the line belongs to `owner`, else NULL. */
static const char *text_of(const char *line, const char *owner) {
    size_t n = strlen(owner);
    return (strncmp(line, owner, n) == 0 && line[n] == '|') ? line + n + 1 : NULL;
}

static void strip_cr(char *s, size_t *len) {
    while (*len > 0 && s[*len - 1] == '\r')
        s[--(*len)] = '\0';
}

/* ---------------------------------------------------------------- opening */
static bool tmp_path(const char *path, char *out, size_t size) {
    int n = snprintf(out, size, "%s.tmp", path);
    return n > 0 && (size_t)n < size;
}

/* A "<path>.tmp" is only trusted when its last line is the closing line: it was written completely. */
static bool is_complete(FILE *fp) {
    char line[LINE_CAP];
    size_t len = 0;
    bool more = false, closed = false;
    while (read_line(fp, line, sizeof(line), &len, &more)) {
        if (more)
            skip_rest_of_line(fp, NULL);
        strip_cr(line, &len);
        if (len > 0)
            closed = !more && strcmp(line, RESERVED_OWNER "|" TRAILER_TEXT) == 0;
    }
    return closed;
}

/* The state file, or (when a crash fell between "remove the old file" and "rename the new one") the complete
 * file that was about to replace it: *from_tmp says which. NULL = there is nothing to read. */
static FILE *open_for_read(const char *path, bool *from_tmp) {
    *from_tmp = false;
    if (path == NULL || path[0] == '\0')
        return NULL;
    FILE *fp = fopen(path, "rb");
    if (fp != NULL)
        return fp;
    char tmp[PATH_LIMIT];
    if (!tmp_path(path, tmp, sizeof(tmp)))
        return NULL;
    fp = fopen(tmp, "rb");
    if (fp == NULL)
        return NULL;
    if (!is_complete(fp)) {
        fclose(fp);
        return NULL;
    }
    rewind(fp);
    *from_tmp = true;
    return fp;
}

/* ---------------------------------------------------------------- reading */
int arc_state_scan(const char *path, const char *owner, ArcStateLineFn fn, void *user) {
    if (!owner_ok(owner))
        return -1;
    bool from_tmp = false;
    FILE *fp = open_for_read(path, &from_tmp);
    if (fp == NULL)
        return -1;
    char line[LINE_CAP];
    size_t len = 0;
    bool more = false;
    int count = 0;
    while (read_line(fp, line, sizeof(line), &len, &more)) {
        if (more) { /* too long to be one of ours */
            skip_rest_of_line(fp, NULL);
            continue;
        }
        strip_cr(line, &len);
        const char *text = text_of(line, owner);
        if (text == NULL || strlen(text) > ARC_STATE_LINE_MAX)
            continue;
        if (fn != NULL)
            fn(text, user);
        count++;
    }
    fclose(fp);
    return count;
}

typedef struct FirstLine {
    char *out;
    size_t size;
    bool got;
} FirstLine;

static void take_first(const char *text, void *user) {
    FirstLine *f = user;
    if (!f->got) {
        arc_strlcpy(f->out, text, f->size);
        f->got = true;
    }
}

bool arc_state_get(const char *path, const char *owner, char *out, size_t size) {
    if (out == NULL || size == 0)
        return false;
    out[0] = '\0';
    FirstLine first = {out, size, false};
    return arc_state_scan(path, owner, take_first, &first) > 0 && first.got;
}

/* ---------------------------------------------------------------- writing */
bool arc_state_put(ArcStateWriter *w, const char *text) {
    if (w == NULL || w->failed)
        return false;
    if (text == NULL || strlen(text) > ARC_STATE_LINE_MAX || strchr(text, '\n') != NULL ||
        strchr(text, '\r') != NULL) {
        w->failed = true;
        return false;
    }
    if (fprintf(w->fp, "%s|%s\n", w->owner, text) < 0) {
        w->failed = true;
        return false;
    }
    w->lines++;
    return true;
}

static bool run_emit(ArcStateWriter *w, ArcStateEmitFn emit, void *user) {
    if (emit != NULL && !emit(w, user))
        w->failed = true;
    return !w->failed;
}

bool arc_state_store(const char *path, const char *owner, ArcStateEmitFn emit, void *user) {
    char tmp[PATH_LIMIT];
    if (path == NULL || path[0] == '\0' || !owner_ok(owner) || !tmp_path(path, tmp, sizeof(tmp)))
        return false;
    bool from_tmp = false;
    FILE *in = open_for_read(path, &from_tmp); /* NULL for a file that does not exist yet */
    if (from_tmp) { /* a crash left only the new file: put it back in place, then carry on from it */
        fclose(in);
        if (rename(tmp, path) != 0)
            return false;
        in = fopen(path, "rb");
    }
    FILE *out = fopen(tmp, "wb");
    if (out == NULL) {
        if (in != NULL)
            fclose(in);
        return false;
    }
    ArcStateWriter w = {out, owner, 0, false};
    fprintf(out, RESERVED_OWNER "|" HEADER_TEXT "\n");

    bool placed = false; /* the owner's new lines are written where its first old line was */
    if (in != NULL) {
        char line[LINE_CAP];
        size_t len = 0;
        bool more = false;
        while (!w.failed && read_line(in, line, sizeof(line), &len, &more)) {
            if (text_of(line, RESERVED_OWNER) != NULL) { /* the opening and closing lines: written afresh */
                if (more)
                    skip_rest_of_line(in, NULL);
                continue;
            }
            if (text_of(line, owner) != NULL) {
                if (more)
                    skip_rest_of_line(in, NULL);
                if (!placed) {
                    placed = true;
                    run_emit(&w, emit, user);
                }
                continue;
            }
            if (len == 0 && !more) /* an empty line carries nothing */
                continue;
            fwrite(line, 1, len, out); /* someone else's line, exactly as it was (NUL and all) */
            if (more)
                skip_rest_of_line(in, out);
            fputc('\n', out);
        }
        fclose(in);
    }
    if (!w.failed && !placed)
        run_emit(&w, emit, user);

    bool ok = !w.failed;
    if (ok)
        fprintf(out, RESERVED_OWNER "|" TRAILER_TEXT "\n");
    if (fflush(out) != 0 || ferror(out))
        ok = false;
    if (fclose(out) != 0)
        ok = false;
    if (!ok) {
        remove(tmp); /* the old file was never touched */
        return false;
    }
#ifdef _WIN32
    remove(path); /* rename() there fails when the target exists; open_for_read() copes with a crash here */
#endif
    if (rename(tmp, path) != 0)
        return false; /* the complete tmp file stays: the next read uses it */
    return true;
}

typedef struct OneLine {
    const char *text;
} OneLine;

static bool emit_one(ArcStateWriter *w, void *user) {
    return arc_state_put(w, ((const OneLine *)user)->text);
}

bool arc_state_set(const char *path, const char *owner, const char *text) {
    OneLine one = {text};
    return arc_state_store(path, owner, emit_one, &one);
}

/* ---------------------------------------------------------------- the files of the old layout */
/* The next line of an old file that is worth keeping: text, not empty, not too long. Rubbish (control
 * characters, binary bytes, an endless line) is skipped, so a damaged file cannot put garbage in the state.
 */
static bool next_old_line(FILE *fp, char *out, size_t cap) {
    size_t len = 0;
    bool more = false;
    while (read_line(fp, out, cap, &len, &more)) {
        if (more) {
            skip_rest_of_line(fp, NULL);
            continue;
        }
        strip_cr(out, &len);
        bool clean = len > 0 && len <= ARC_STATE_LINE_MAX && strlen(out) == len;
        for (size_t i = 0; clean && i < len; i++) {
            unsigned char c = (unsigned char)out[i];
            if ((c < 0x20 && c != '\t') || c == 0x7F)
                clean = false;
        }
        if (clean)
            return true;
    }
    return false;
}

typedef struct OldFile {
    FILE *fp;
    int taken;
} OldFile;

static bool emit_old_lines(ArcStateWriter *w, void *user) {
    OldFile *old = user;
    char line[LINE_CAP];
    while (next_old_line(old->fp, line, sizeof(line))) {
        if (!arc_state_put(w, line))
            return false;
        old->taken++;
    }
    return old->taken > 0 || arc_state_put(w, ""); /* damaged or empty: still an answer */
}

/* The lines now in the state file against the usable lines of the old file, in order. */
typedef struct Compare {
    FILE *fp;
    int expect; /* usable lines the old file had (0: the state file must hold one empty line) */
    bool same;
} Compare;

static void compare_line(const char *text, void *user) {
    Compare *c = user;
    char line[LINE_CAP];
    if (c->expect == 0) {
        if (text[0] != '\0')
            c->same = false;
    } else if (!next_old_line(c->fp, line, sizeof(line)) || strcmp(text, line) != 0) {
        c->same = false;
    }
}

bool arc_state_import(const char *path, const char *owner, const char *old_file) {
    if (path == NULL || path[0] == '\0' || old_file == NULL || old_file[0] == '\0' || !owner_ok(owner))
        return false;
    if (arc_state_scan(path, owner, NULL, NULL) > 0)
        return false; /* the state file already has an answer: the old file is left alone */
    FILE *old = fopen(old_file, "rb");
    if (old == NULL)
        return false;
    OldFile feed = {old, 0};
    bool stored = arc_state_store(path, owner, emit_old_lines, &feed);
    fclose(old);
    if (!stored)
        return false;

    old = fopen(old_file, "rb"); /* read both back: the old file goes only when the new lines are the same */
    if (old == NULL)
        return true;
    Compare cmp = {old, feed.taken, true};
    int lines = arc_state_scan(path, owner, compare_line, &cmp);
    char more_lines[LINE_CAP];
    bool nothing_left = feed.taken == 0 || !next_old_line(old, more_lines, sizeof(more_lines));
    fclose(old);
    if (lines == (feed.taken > 0 ? feed.taken : 1) && cmp.same && nothing_left)
        remove(old_file);
    return true;
}
