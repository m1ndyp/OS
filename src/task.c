#include <stddef.h>
#include "task.h"
#include "scheduler.h"

static tTaskMgr *g_mgr = NULL;

static tTaskStruct *find_task(tPid pid) {
    if (g_mgr == NULL || pid < 0)
        return NULL;
    for (int i = 0; i < g_mgr->size; i++) {
        if (g_mgr->tasks[i].pid == pid)
            return &g_mgr->tasks[i];
    }
    return NULL;
}

int init_taskMgr(tTaskMgr *task_mgr) {
    if (task_mgr == NULL || task_mgr->tasks == NULL || task_mgr->size == 0)
        return -1;

    g_mgr = task_mgr;
    for (int i = 0; i < task_mgr->size; i++) {
        task_mgr->tasks[i].pid = -1;
        task_mgr->tasks[i].ppid = -1;
        task_mgr->tasks[i].priority = 0;
        task_mgr->tasks[i].signals = 0;
        task_mgr->tasks[i].state = TASK_STATE_READY;
        task_mgr->tasks[i].uid = 0;
        task_mgr->tasks[i].runtime = 0;
        task_mgr->tasks[i].start_time = 0;
        task_mgr->tasks[i].exit_code = 0;
    }

    task_mgr->tasks[0].pid = 0;
    task_mgr->tasks[0].start_time = get_total_runtime();
    return 0;
}

void destroy_taskMgr() {
    g_mgr = NULL;
}

const tTaskMgr *get_taskMgr() {
    return g_mgr;
}

tPid create_task(uint8_t priority, tPid ppid, uint8_t uid) {
    if (!g_mgr) return -3;
    if (ppid < 0 || priority > 15) return -2;

    tTaskStruct *parent = find_task(ppid);
    if (!parent || parent->state == TASK_STATE_TERMINATED)
        return -4;

    int free_idx = -1;
    for (int i = 0; i < g_mgr->size; i++) {
        if (g_mgr->tasks[i].pid == -1) {
            free_idx = i;
            break;
        }
    }
    if (free_idx == -1) return -1;

    tPid pid = 1;
    while (find_task(pid) != NULL)
        pid++;

    tTaskStruct *t = &g_mgr->tasks[free_idx];
    t->pid = pid;
    t->ppid = ppid;
    t->priority = priority;
    t->signals = 0;
    t->state = TASK_STATE_READY;
    t->uid = uid;
    t->runtime = 0;
    t->start_time = get_total_runtime();
    t->exit_code = 0;

    return pid;
}

int terminate_task(tPid pid, int exit_code) {
    if (!g_mgr) return -3;
    if (pid == 0) return -1;

    tTaskStruct *t = find_task(pid);
    if (!t || t->state == TASK_STATE_TERMINATED)
        return -1;

    t->state = TASK_STATE_TERMINATED;
    t->exit_code = exit_code;

    tTaskStruct *p = find_task(t->ppid);
    if (p && p->state != TASK_STATE_TERMINATED)
        p->signals |= TASK_SIG_CHILD;

    return 0;
}

int destroy_task(tPid pid) {
    if (!g_mgr) return -3;
    if (pid == 0) return -1;

    tTaskStruct *t = find_task(pid);
    if (!t) return -1;

    t->pid = -1;
    t->ppid = -1;
    t->priority = 0;
    t->signals = 0;
    t->state = TASK_STATE_READY;
    t->uid = 0;
    t->runtime = 0;
    t->start_time = 0;
    t->exit_code = 0;
    return 0;
}

int send_signal(tPid pid, uint8_t signal) {
    if (!g_mgr) return -3;

    tTaskStruct *t = find_task(pid);
    if (!t || t->state == TASK_STATE_TERMINATED)
        return -1;

    t->signals |= signal & (TASK_SIG_TERM | TASK_SIG_CHILD);
    return 0;
}

int block_task(tPid pid) {
    if (!g_mgr) return -3;

    tTaskStruct *t = find_task(pid);
    if (!t || t->state == TASK_STATE_TERMINATED)
        return -1;

    t->state = TASK_STATE_BLOCKED;
    return 0;
}

int unblock_task(tPid pid) {
    if (!g_mgr) return -3;

    tTaskStruct *t = find_task(pid);
    if (!t || t->state == TASK_STATE_TERMINATED)
        return -1;

    t->state = TASK_STATE_READY;
    return 0;
}
