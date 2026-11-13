/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * dirlist [DIRECTORY]: a directory listing must show the names that exist
 * now, whatever listing the controller kept (fs.c): after a create, an
 * unlink, a mkdir, an rmdir, a rename of a file, and a rename of a
 * directory followed by a new directory under the old name. Prints
 * DIRLIST PASS, or the step that failed. The same program passes on Linux. */
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char base[400];
static const char *at(const char *name) { static char p[4][512]; static int i; i = (i + 1) & 3; snprintf(p[i], sizeof(p[i]), "%s/%s", base, name); return p[i]; }
static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
/* the names of a directory, sorted and joined by spaces, without . and .. */
static const char *list(const char *dir)
{
    static char out[4096];
    char *names[256]; int n = 0;
    DIR *d = opendir(dir);
    out[0] = 0;
    if (!d) return "(cannot open)";
    for (struct dirent *e; n < 256 && (e = readdir(d)); )
        if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) names[n++] = strdup(e->d_name);
    closedir(d);
    qsort(names, (size_t)n, sizeof(names[0]), cmp);
    for (int i = 0; i < n; ++i) { if (i) strcat(out, " "); strcat(out, names[i]); free(names[i]); }
    return out;
}
static int fails;
static void expect(const char *step, const char *dir, const char *want)
{
    const char *got = list(dir);
    if (strcmp(got, want)) { printf("DIRLIST FAIL %s: got \"%s\" want \"%s\"\n", step, got, want); ++fails; }
}
static void touch(const char *path) { int f = open(path, O_WRONLY | O_CREAT, 0644); if (f >= 0) close(f); }

int main(int argc, char **argv)
{
    snprintf(base, sizeof(base), "%s/dirlist.tmp", argc > 1 ? argv[1] : "/home/aros");
    mkdir(base, 0755);
    expect("empty", base, "");
    touch(at("one"));
    expect("create", base, "one");
    expect("again", base, "one");
    touch(at("two"));
    mkdir(at("sub"), 0755);
    expect("create and mkdir", base, "one sub two");
    unlink(at("one"));
    expect("unlink", base, "sub two");
    rename(at("two"), at("three"));
    expect("rename", base, "sub three");
    touch(at("sub/inner"));
    expect("create below", at("sub"), "inner");
    rename(at("sub"), at("moved"));
    expect("rename directory", base, "moved three");
    expect("moved contents", at("moved"), "inner");
    mkdir(at("sub"), 0755);
    touch(at("sub/other"));
    expect("new directory under the old name", at("sub"), "other");
    expect("both", base, "moved sub three");
    /* a descriptor opened before a change and listed after it */
    DIR *held = opendir(base);
    touch(at("late"));
    expect("create while another descriptor is open", base, "late moved sub three");
    if (held) closedir(held);
    unlink(at("late")); unlink(at("sub/other")); rmdir(at("sub"));
    expect("rmdir", base, "moved three");
    unlink(at("moved/inner")); rmdir(at("moved")); unlink(at("three"));
    expect("emptied", base, "");
    rmdir(base);
    if (!fails) puts("DIRLIST PASS");
    return fails != 0;
}
