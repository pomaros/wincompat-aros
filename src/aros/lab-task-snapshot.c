/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/exec.h>
#include <proto/task.h>
#include <proto/kernel.h>
#include <exec/tasks.h>
#include <resources/task.h>
#include <devices/timer.h>
#include <stdio.h>
#include <stdint.h>

APTR TaskResBase;
APTR KernelBase;
int __stack = 131072;
/* Copy under the task-list lock; perform no output or allocation while held. */
static struct row {
    uintptr_t address;
    unsigned state;
    int priority;
    unsigned long wait, received;
    IPTR cpu;
    uint64_t cpu_us, started_us;
    unsigned time_fields_valid;
    char name[96];
} rows[1024];

int main(void)
{
    TaskResBase = OpenResource((CONST_STRPTR)"task.resource");
    if (!TaskResBase) return 20;
    KernelBase = OpenResource((CONST_STRPTR)"kernel.resource");
    /* The selected SMP query copies fields. UP opens timer.device, which
     * must not happen while this snapshot holds the task-list lock. */
    int query_times = KernelBase && KrnGetCPUCount() > 1;
    struct TaskList *list = LockTaskList(LTF_ALL);
    if (!list) return 21;
    unsigned count = 0;
    struct Task *task;
    while (count < 1024 && (task = NextTaskEntry(list, LTF_ALL))) {
        struct row *r = &rows[count++];
        r->address = (uintptr_t)task;
        r->state = task->tc_State; r->priority = task->tc_Node.ln_Pri;
        r->wait = task->tc_SigWait; r->received = task->tc_SigRecvd;
        struct timeval used = {0}, started = {0};
        used.tv_micro = started.tv_micro = 1000001;
        r->cpu = ~(IPTR)0;
        struct TagItem tags[] = {
            {TaskTag_CPUTime, (IPTR)&used},
            {TaskTag_StartTime, (IPTR)&started},
            {TaskTag_CPUNumber, (IPTR)&r->cpu},
            {TAG_DONE, 0}
        };
        if (query_times) QueryTaskTagList(task, tags);
        r->time_fields_valid = used.tv_micro < 1000000 && started.tv_micro < 1000000;
        r->cpu_us = (uint64_t)used.tv_secs * 1000000 + used.tv_micro;
        r->started_us = (uint64_t)started.tv_secs * 1000000 + started.tv_micro;
        const char *name = (const char *)task->tc_Node.ln_Name;
        if (name) for (unsigned i = 0; i < sizeof(r->name)-1 && name[i]; ++i)
            r->name[i] = name[i];
    }
    int truncated = count == 1024 && NextTaskEntry(list, LTF_ALL) != NULL;
    UnLockTaskList(list, LTF_ALL);
    for (unsigned i = 0; i < count; ++i) {
        struct row *r = &rows[i];
        printf("TASK address=%p state=%u priority=%d wait=%lx received=%lx cpu=%lu cpu_us=%llu started_us=%llu time_fields_valid=%u name=%s\n",
               (void *)r->address, r->state, r->priority, r->wait, r->received, (unsigned long)r->cpu,
               (unsigned long long)r->cpu_us, (unsigned long long)r->started_us, r->time_fields_valid, r->name);
    }
    printf("TASK_SNAPSHOT count=%u truncated=%d\n", count, truncated);
    /* Some kernels return well-formed zeros for unsupported SMP accounting. */
    puts("TASK_TIME kernel_support=unverified zero_does_not_establish_idle=1");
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
