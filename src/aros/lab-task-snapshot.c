/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/exec.h>
#include <proto/task.h>
#include <exec/tasks.h>
#include <resources/task.h>
#include <stdio.h>
#include <stdint.h>

APTR TaskResBase;
int __stack = 131072;
/* Copy under the task-list lock; perform no output or allocation while held. */
static struct row {
    uintptr_t address;
    unsigned state;
    int priority;
    unsigned long wait, received;
    char name[96];
} rows[1024];

int main(void)
{
    TaskResBase = OpenResource((CONST_STRPTR)"task.resource");
    if (!TaskResBase) return 20;
    struct TaskList *list = LockTaskList(LTF_ALL);
    if (!list) return 21;
    unsigned count = 0;
    struct Task *task;
    while (count < 1024 && (task = NextTaskEntry(list, LTF_ALL))) {
        struct row *r = &rows[count++];
        r->address = (uintptr_t)task;
        r->state = task->tc_State; r->priority = task->tc_Node.ln_Pri;
        r->wait = task->tc_SigWait; r->received = task->tc_SigRecvd;
        const char *name = (const char *)task->tc_Node.ln_Name;
        if (name) for (unsigned i = 0; i < sizeof(r->name)-1 && name[i]; ++i)
            r->name[i] = name[i];
    }
    int truncated = count == 1024 && NextTaskEntry(list, LTF_ALL) != NULL;
    UnLockTaskList(list, LTF_ALL);
    for (unsigned i = 0; i < count; ++i) {
        struct row *r = &rows[i];
        printf("TASK address=%p state=%u priority=%d wait=%lx received=%lx name=%s\n",
               (void *)r->address, r->state, r->priority, r->wait, r->received, r->name);
    }
    printf("TASK_SNAPSHOT count=%u truncated=%d\n", count, truncated);
    const char *libraries[] = {"intuition.library", "graphics.library", "cybergraphics.library", "keymap.library"};
    for (unsigned i = 0; i < sizeof(libraries)/sizeof(*libraries); ++i) {
        struct Library *base = OpenLibrary((CONST_STRPTR)libraries[i], 0);
        if (!base) continue;
        unsigned opens = base->lib_OpenCnt;
        CloseLibrary(base);
        printf("LIBRARY name=%s opens_including_snapshot=%u\n", libraries[i], opens);
    }
    return truncated ? 22 : 0;
}
