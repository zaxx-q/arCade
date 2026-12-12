#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arcade/state.h"
#include "arcade_test.h"

#define F "arcade_test_state.tmp"
#define F_TMP F ".tmp"
#define OLD "arcade_test_state_old.tmp"
#define HEAD "arcade|1\n"
#define TAIL "arcade|end\n"

/* ---------------------------------------------------------------- helpers */
static void write_file(const char *path, const char *text) {
    FILE *fp = fopen(path, "wb");
    if (fp != NULL) {
        fputs(text, fp);
        fclose(fp);
    }
}

static void write_bytes(const char *path, const char *bytes, size_t n) {
    FILE *fp = fopen(path, "wb");
    if (fp != NULL) {
        fwrite(bytes, 1, n, fp);
        fclose(fp);
    }
}

/* The whole file into a static buffer ("<missing>" when there is none). */
static const char *slurp(const char *path) {
    static char buf[20000];
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return "<missing>";
    size_t n = fread(buf, 1, sizeof(buf) - 1, fp);
    buf[n] = '\0';
    fclose(fp);
    return buf;
}

static bool exists(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (fp != NULL)
        fclose(fp);
    return fp != NULL;
}

static void clean(void) {
    remove(F);
    remove(F_TMP);
    remove(OLD);
}

/* The lines of an owner joined with ';' */
static void join_cb(const char *text, void *user) {
    char *s = user;
    if (s[0] != '\0')
        strcat(s, ";");
    strcat(s, text);
}

static const char *lines_of(const char *path, const char *owner) {
    static char s[4000];
    s[0] = '\0';
    arc_state_scan(path, owner, join_cb, s);
    return s;
}

typedef struct Lines {
    const char *const *text;
    int n;
} Lines;

static bool emit_lines(ArcStateWriter *w, void *user) {
    const Lines *l = user;
    for (int i = 0; i < l->n; i++)
        if (!arc_state_put(w, l->text[i]))
            return false;
    return true;
}

static bool store3(const char *owner, const char *a, const char *b, const char *c) {
    const char *t[3] = {a, b, c};
    int n = c != NULL ? 3 : (b != NULL ? 2 : (a != NULL ? 1 : 0));
    Lines l = {t, n};
    return arc_state_store(F, owner, emit_lines, &l);
}

/* ---------------------------------------------------------------- tests */
static void test_paths_join_with_or_without_a_slash(void) {
    char p[200];
    arc_data_path("/data/arcade", "state.txt", p, sizeof(p));
    CHECK_STR_EQ(p, "/data/arcade/state.txt");
    arc_data_path("/data/arcade/", "state.txt", p, sizeof(p));
    CHECK_STR_EQ(p, "/data/arcade/state.txt");
    arc_data_path("C:\\Games\\arCade\\", "x.txt", p, sizeof(p));
    CHECK_STR_EQ(p, "C:\\Games\\arCade\\x.txt");
    arc_data_path("", "x.txt", p, sizeof(p)); /* the current folder */
    CHECK_STR_EQ(p, "x.txt");
    arc_data_path(NULL, "x.txt", p, sizeof(p));
    CHECK_STR_EQ(p, "x.txt");
    arc_state_path("/d", p, sizeof(p));
    CHECK_STR_EQ(p, "/d/" ARC_STATE_FILE);
    char tiny[6]; /* too small: cut, but always a string */
    arc_data_path("/data", "state.txt", tiny, sizeof(tiny));
    CHECK_EQ_INT(strlen(tiny), 5);
}

static void test_store_then_scan_round_trip(void) {
    clean();
    CHECK_EQ_INT(arc_state_scan(F, "alpha", NULL, NULL), -1); /* no file yet */
    CHECK(store3("alpha", "one", "two|with|bars", "three"));
    CHECK_STR_EQ(slurp(F), HEAD "alpha|one\nalpha|two|with|bars\nalpha|three\n" TAIL);
    CHECK_STR_EQ(lines_of(F, "alpha"), "one;two|with|bars;three");
    CHECK_EQ_INT(arc_state_scan(F, "alpha", NULL, NULL), 3);
    CHECK_EQ_INT(arc_state_scan(F, "beta", NULL, NULL), 0); /* a file, but nothing of beta's */
    CHECK(!exists(F_TMP));                                  /* the tmp file became the file */
    clean();
}

static void test_an_owner_only_replaces_its_own_lines(void) {
    clean();
    /* a hand-made file: three owners, a line nobody understands, an owner name that is not valid, a CRLF
     * line, an empty line */
    write_file(F, "arcade|1\n"
                  "alpha|old1\n"
                  "beta|keep me\n"
                  "this is not a line of anybody\n"
                  "\n"
                  "alpha|old2\n"
                  "Gamma|Upper|case\n"
                  "beta|and me\r\n"
                  "delta|last\n"
                  "arcade|end\n");
    CHECK(store3("alpha", "new1", "new2", "new3"));
    /* alpha's new lines take the place of its first old line, the second old line is gone, the rest is as it
     * was (the empty line carries nothing and goes; the CRLF line keeps its \r) */
    CHECK_STR_EQ(slurp(F), HEAD "alpha|new1\nalpha|new2\nalpha|new3\n"
                                "beta|keep me\n"
                                "this is not a line of anybody\n"
                                "Gamma|Upper|case\n"
                                "beta|and me\r\n"
                                "delta|last\n" TAIL);
    CHECK_STR_EQ(lines_of(F, "beta"), "keep me;and me"); /* scan strips the \r */
    CHECK_STR_EQ(lines_of(F, "delta"), "last");
    clean();
}

static void test_a_new_owner_goes_last_and_an_empty_store_removes_it(void) {
    clean();
    CHECK(store3("alpha", "a", NULL, NULL));
    CHECK(store3("beta", "b", NULL, NULL));
    CHECK_STR_EQ(slurp(F), HEAD "alpha|a\nbeta|b\n" TAIL);
    CHECK(store3("alpha", NULL, NULL, NULL)); /* puts nothing: alpha is gone */
    CHECK_STR_EQ(slurp(F), HEAD "beta|b\n" TAIL);
    CHECK_EQ_INT(arc_state_scan(F, "alpha", NULL, NULL), 0);
    CHECK(store3("alpha", "again", NULL, NULL)); /* and comes back at the end */
    CHECK_STR_EQ(slurp(F), HEAD "beta|b\nalpha|again\n" TAIL);
    clean();
}

static void test_long_lines_are_kept_by_others_and_skipped_by_scan(void) {
    clean();
    static char big[5000];
    memset(big, 'x', sizeof(big) - 1);
    big[sizeof(big) - 1] = '\0';
    char file[12000];
    snprintf(file, sizeof(file), "beta|%s\nalpha|%s\nalpha|short\nbeta|after\n", big, big);
    write_file(F, file);

    CHECK_STR_EQ(lines_of(F, "alpha"), "short"); /* the endless one is skipped, not cut */
    CHECK_STR_EQ(lines_of(F, "beta"), "after");

    CHECK(store3("alpha", "fresh", NULL, NULL));
    char want[12000];
    snprintf(want, sizeof(want), HEAD "beta|%s\nalpha|fresh\nbeta|after\n" TAIL, big);
    CHECK_STR_EQ(slurp(F), want); /* beta's long line is byte for byte as it was; alpha's is gone */

    /* the limit itself: exactly ARC_STATE_LINE_MAX characters pass, one more does not */
    char at_limit[ARC_STATE_LINE_MAX + 2];
    memset(at_limit, 'y', sizeof(at_limit));
    at_limit[ARC_STATE_LINE_MAX] = '\0';
    CHECK(arc_state_set(F, "alpha", at_limit));
    CHECK_EQ_INT(strlen(lines_of(F, "alpha")), ARC_STATE_LINE_MAX);
    at_limit[ARC_STATE_LINE_MAX] = 'y';
    at_limit[ARC_STATE_LINE_MAX + 1] = '\0';
    CHECK(!arc_state_set(F, "alpha", at_limit)); /* refused, and the old line is still there */
    CHECK_EQ_INT(strlen(lines_of(F, "alpha")), ARC_STATE_LINE_MAX);
    /* the longest owner name has the same room for its text */
    char long_owner[ARC_STATE_OWNER_MAX];
    memset(long_owner, 'o', sizeof(long_owner));
    long_owner[ARC_STATE_OWNER_MAX - 1] = '\0';
    at_limit[ARC_STATE_LINE_MAX] = '\0';
    CHECK(arc_state_set(F, long_owner, at_limit));
    CHECK_EQ_INT(strlen(lines_of(F, long_owner)), ARC_STATE_LINE_MAX);

    /* a hand-edited line a little over the limit still fits the read buffer, but is not handed out */
    char edited[ARC_STATE_LINE_MAX + 100];
    int head = snprintf(edited, sizeof(edited), "alpha|");
    memset(edited + head, 'w', (size_t)ARC_STATE_LINE_MAX + 1);
    snprintf(edited + head + ARC_STATE_LINE_MAX + 1, 20, "\nalpha|fine\n");
    write_file(F, edited);
    CHECK_STR_EQ(lines_of(F, "alpha"), "fine");
    clean();
}

static void test_binary_rubbish_does_not_confuse_other_owners(void) {
    clean();
    const char raw[] = "alpha|mine\n\x01\x02\xff\x00 and a NUL\nbeta|x\x00y\nalpha|tail\n";
    write_bytes(F, raw, sizeof(raw) - 1);
    CHECK_STR_EQ(lines_of(F, "alpha"), "mine;tail");
    CHECK(store3("alpha", "new", NULL, NULL));
    FILE *fp = fopen(F, "rb"); /* the rubbish lines are copied with their bytes, NUL included */
    CHECK(fp != NULL);
    char buf[300];
    size_t n = fread(buf, 1, sizeof(buf), fp);
    fclose(fp);
    const char want[] = HEAD "alpha|new\n\x01\x02\xff\x00 and a NUL\nbeta|x\x00y\n" TAIL;
    CHECK_EQ_INT(n, sizeof(want) - 1);
    CHECK(memcmp(buf, want, n) == 0);
    clean();
}

typedef struct Failing {
    int puts_before_failing;
    const char *bad;
} Failing;

static bool emit_then_fail(ArcStateWriter *w, void *user) {
    const Failing *f = user;
    for (int i = 0; i < f->puts_before_failing; i++)
        arc_state_put(w, "partial");
    if (f->bad != NULL)
        arc_state_put(w, f->bad); /* refused: the writer remembers */
    return f->bad != NULL ? true : false;
}

static void test_a_failed_store_leaves_the_file_as_it_was(void) {
    clean();
    CHECK(store3("alpha", "a1", "a2", NULL));
    CHECK(store3("beta", "b1", NULL, NULL));
    char before[2000];
    snprintf(before, sizeof(before), "%s", slurp(F));

    Failing say_no = {2, NULL}; /* emit returns false after two lines */
    CHECK(!arc_state_store(F, "alpha", emit_then_fail, &say_no));
    CHECK_STR_EQ(slurp(F), before);
    CHECK(!exists(F_TMP));

    Failing newline = {1, "two\nlines"}; /* a newline would forge a second line */
    CHECK(!arc_state_store(F, "alpha", emit_then_fail, &newline));
    CHECK_STR_EQ(slurp(F), before);
    Failing carriage = {0, "tail\r"};
    CHECK(!arc_state_store(F, "alpha", emit_then_fail, &carriage));
    CHECK_STR_EQ(slurp(F), before);
    CHECK(!arc_state_set(F, "alpha", NULL));
    CHECK_STR_EQ(slurp(F), before);
    CHECK(!exists(F_TMP));
    clean();
}

static void test_bad_owners_and_paths_are_refused(void) {
    clean();
    const char *bad[] = {"", "Upper", "has space", "pipe|bar", "arcade", "dash-ed", NULL};
    for (int i = 0; bad[i] != NULL; i++) {
        CHECK(!arc_state_set(F, bad[i], "x"));
        CHECK_EQ_INT(arc_state_scan(F, bad[i], NULL, NULL), -1);
    }
    CHECK(!arc_state_set(F, NULL, "x"));
    char too_long[ARC_STATE_OWNER_MAX + 1];
    memset(too_long, 'a', sizeof(too_long));
    too_long[ARC_STATE_OWNER_MAX] = '\0';
    CHECK(!arc_state_set(F, too_long, "x"));
    CHECK(!exists(F)); /* nothing was created along the way */

    CHECK(!arc_state_set("", "alpha", "x")); /* "" = no disk at all */
    CHECK(!arc_state_set(NULL, "alpha", "x"));
    CHECK_EQ_INT(arc_state_scan("", "alpha", NULL, NULL), -1);
    char out[16] = "keep";
    CHECK(!arc_state_get("", "alpha", out, sizeof(out)));
    CHECK_STR_EQ(out, ""); /* cleared, so a caller never reads stale text */
    CHECK(!arc_state_set("no_such_dir/state.txt", "alpha", "x"));
    CHECK(!arc_state_get(F, "alpha", NULL, 0));
}

static void test_get_set_one_line(void) {
    clean();
    char out[32];
    CHECK(!arc_state_get(F, "online", out, sizeof(out)));
    CHECK(arc_state_set(F, "online", "enabled|1"));
    CHECK(arc_state_get(F, "online", out, sizeof(out)));
    CHECK_STR_EQ(out, "enabled|1");
    CHECK(arc_state_set(F, "online", "enabled|0")); /* replaced, not added */
    CHECK(arc_state_get(F, "online", out, sizeof(out)));
    CHECK_STR_EQ(out, "enabled|0");
    CHECK_EQ_INT(arc_state_scan(F, "online", NULL, NULL), 1);

    write_file(F, "online|first\nonline|second\n"); /* more than one: the first answers */
    CHECK(arc_state_get(F, "online", out, sizeof(out)));
    CHECK_STR_EQ(out, "first");
    char small[4]; /* a small buffer gets the start of the line, still a string */
    CHECK(arc_state_get(F, "online", small, sizeof(small)));
    CHECK_STR_EQ(small, "fir");
    CHECK(!arc_state_get(F, "other", out, sizeof(out)));
    clean();
}

static void test_a_crash_between_remove_and_rename_is_recovered(void) {
    clean();
    CHECK(store3("alpha", "kept", NULL, NULL));
    CHECK_EQ_INT(rename(F, F_TMP), 0); /* the crash: the old file is gone, the new one is complete */
    CHECK(!exists(F));
    CHECK_STR_EQ(lines_of(F, "alpha"), "kept");
    CHECK(store3("beta", "next", NULL, NULL)); /* writing carries on from the recovered file */
    CHECK_STR_EQ(lines_of(F, "alpha"), "kept");
    CHECK_STR_EQ(lines_of(F, "beta"), "next");
    CHECK(exists(F));
    CHECK(!exists(F_TMP));

    clean();
    write_file(F_TMP,
               "arcade|1\nalpha|half"); /* a crash while writing the very first file: no closing line */
    CHECK_EQ_INT(arc_state_scan(F, "alpha", NULL, NULL), -1);
    write_file(F_TMP, "arcade|1\nalpha|whole\narcade|end\n");
    CHECK_STR_EQ(lines_of(F, "alpha"), "whole");
    write_file(F, HEAD "alpha|real\n" TAIL); /* a real file always wins over a tmp file */
    CHECK_STR_EQ(lines_of(F, "alpha"), "real");
    clean();
}

static void test_import_moves_an_old_file_once(void) {
    clean();
    write_file(OLD, "enabled|1\n");
    CHECK(store3("beta", "mine", NULL, NULL));
    CHECK(arc_state_import(F, "online", OLD));
    CHECK_STR_EQ(lines_of(F, "online"), "enabled|1");
    CHECK_STR_EQ(lines_of(F, "beta"), "mine");  /* the others are untouched */
    CHECK(!exists(OLD));                        /* verified, so the old file is gone */
    CHECK(!arc_state_import(F, "online", OLD)); /* and a second go finds nothing to do */

    /* the owner already answered: the old file is NOT used and NOT deleted (it may be newer data from an
     * older build, and the state file wins) */
    write_file(OLD, "enabled|0\n");
    CHECK(!arc_state_import(F, "online", OLD));
    CHECK_STR_EQ(lines_of(F, "online"), "enabled|1");
    CHECK_STR_EQ(slurp(OLD), "enabled|0\n");

    /* nothing to import: the state file is not even created */
    clean();
    CHECK(!arc_state_import(F, "online", OLD));
    CHECK(!exists(F));
    CHECK(!arc_state_import("", "online", OLD));
    CHECK(!arc_state_import(F, "online", ""));
    CHECK(!arc_state_import(F, "Bad Owner", OLD));
    clean();
}

static void test_import_keeps_every_good_line_in_order_and_drops_rubbish(void) {
    clean();
    char huge[ARC_STATE_LINE_MAX + 50];
    memset(huge, 'z', sizeof(huge));
    huge[sizeof(huge) - 1] = '\0';
    char old[3000];
    snprintf(old, sizeof(old),
             "1|ana|900|1700000001\r\n"
             "\n"
             "bell\a|inside\n"
             "2|budi|800|1700000002\n"
             "%s\n"
             "tab\tseparated|ok\n"
             "last line without newline",
             huge);
    write_file(OLD, old);
    CHECK(arc_state_import(F, "cache", OLD));
    CHECK_STR_EQ(lines_of(F, "cache"),
                 "1|ana|900|1700000001;2|budi|800|1700000002;tab\tseparated|ok;last line without newline");
    CHECK(!exists(OLD));
    clean();
}

static void test_import_of_a_damaged_file_still_counts_as_an_answer(void) {
    clean();
    write_file(OLD, ""); /* an empty old file */
    CHECK(arc_state_import(F, "online", OLD));
    char out[16];
    CHECK(arc_state_get(F, "online", out, sizeof(out))); /* one empty line: the owner can read "off" */
    CHECK_STR_EQ(out, "");
    CHECK_EQ_INT(arc_state_scan(F, "online", NULL, NULL), 1);
    CHECK(!exists(OLD));

    clean();
    const char junk[] = "\x01\x02\x03\n\xff\xfe\x00\x00\n";
    write_bytes(OLD, junk, sizeof(junk) - 1); /* nothing but binary */
    CHECK(arc_state_import(F, "online", OLD));
    CHECK_EQ_INT(arc_state_scan(F, "online", NULL, NULL), 1);
    CHECK(arc_state_get(F, "online", out, sizeof(out)));
    CHECK_STR_EQ(out, "");
    CHECK_STR_EQ(slurp(F), HEAD "online|\n" TAIL);
    clean();
}

static void test_import_that_cannot_be_stored_keeps_the_old_file(void) {
    clean();
    write_file(OLD, "enabled|1\n");
    CHECK(!arc_state_import("no_such_dir/state.txt", "online", OLD)); /* the disk says no */
    CHECK_STR_EQ(slurp(OLD), "enabled|1\n");
    clean();
}

/* Many owners writing in turn never disturb each other: after any sequence of stores, each owner holds
 * exactly what it stored last. */
static void test_owners_stay_independent_over_many_writes(void) {
    clean();
    const char *owners[4] = {"alpha", "beta", "gamma", "delta"};
    char want[4][400] = {{0}, {0}, {0}, {0}};
    unsigned seed = 12345u;
    for (int step = 0; step < 300; step++) {
        seed = seed * 1103515245u + 12345u;
        int who = (int)((seed >> 16) % 4u);
        int n = (int)((seed >> 8) % 5u); /* 0..4 lines */
        char text[5][40];
        const char *t[5];
        want[who][0] = '\0';
        for (int i = 0; i < n; i++) {
            snprintf(text[i], sizeof(text[i]), "%s|%d|%u", owners[who], step, (seed >> (i + 1)) & 0xFFu);
            t[i] = text[i];
            if (i > 0)
                strcat(want[who], ";");
            strcat(want[who], text[i]);
        }
        Lines l = {t, n};
        CHECK(arc_state_store(F, owners[who], emit_lines, &l));
        for (int k = 0; k < 4; k++)
            CHECK_STR_EQ(lines_of(F, owners[k]), want[k]);
    }
    clean();
}

int main(void) {
    RUN(test_paths_join_with_or_without_a_slash);
    RUN(test_store_then_scan_round_trip);
    RUN(test_an_owner_only_replaces_its_own_lines);
    RUN(test_a_new_owner_goes_last_and_an_empty_store_removes_it);
    RUN(test_long_lines_are_kept_by_others_and_skipped_by_scan);
    RUN(test_binary_rubbish_does_not_confuse_other_owners);
    RUN(test_a_failed_store_leaves_the_file_as_it_was);
    RUN(test_bad_owners_and_paths_are_refused);
    RUN(test_get_set_one_line);
    RUN(test_a_crash_between_remove_and_rename_is_recovered);
    RUN(test_import_moves_an_old_file_once);
    RUN(test_import_keeps_every_good_line_in_order_and_drops_rubbish);
    RUN(test_import_of_a_damaged_file_still_counts_as_an_answer);
    RUN(test_import_that_cannot_be_stored_keeps_the_old_file);
    RUN(test_owners_stay_independent_over_many_writes);
    return TEST_SUMMARY();
}
