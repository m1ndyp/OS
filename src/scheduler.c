#include <stddef.h>
#include <stdlib.h>
#include "scheduler.h"
#include "task.h"

static tScheduler *g_sched = NULL;
static int last_idx = -1;
static int32_t user_ticks[256];
static int user_last_idx[256];
static int last_uid = 255;

void init_scheduler(tScheduler *scheduler) {
    g_sched = scheduler;
    last_idx = -1;
    last_uid = 255;
    for (int i = 0; i < 256; i++) {
        user_ticks[i] = 0;
        user_last_idx[i] = -1;
    }

    if (!scheduler) return;
    scheduler->current_task = -1;
    scheduler->task_runtime = 0;
    scheduler->total_runtime = -1;
    srand(scheduler->seed);
}

void destroy_scheduler() {
    g_sched = NULL;
    last_idx = -1;
    last_uid = 255;
    for (int i = 0; i < 256; i++) {
        user_ticks[i] = 0;
        user_last_idx[i] = -1;
    }
}

int32_t get_total_runtime() {
    if (!g_sched || g_sched->total_runtime < 0)
        return 0;
    return g_sched->total_runtime;
}

tPid schedule() {
    if (!g_sched) return -1;

    const tTaskMgr *mgr = get_taskMgr();
    g_sched->task_runtime++;
    g_sched->total_runtime++;

    if (!mgr) {
        g_sched->current_task = -1;
        g_sched->task_runtime = 0;
        return -1;
    }

    int cur = -1;
    if (g_sched->current_task >= 0) {
        for (int i = 0; i < mgr->size; i++) {
            if (mgr->tasks[i].pid == g_sched->current_task) {
                cur = i;
                break;
            }
        }
    }
    if (cur >= 0) {
        mgr->tasks[cur].runtime++;
        user_ticks[mgr->tasks[cur].uid]++;
    }

    for (int i = 0; i < mgr->size; i++) {
        tTaskStruct *t = &mgr->tasks[i];
        if (t->pid >= 0 && t->state == TASK_STATE_READY && (t->signals & TASK_SIG_CHILD)) {
            t->signals &= ~TASK_SIG_CHILD;
            for (int j = 0; j < mgr->size; j++) {
                if (mgr->tasks[j].pid >= 0 && mgr->tasks[j].ppid == t->pid &&
                    mgr->tasks[j].state == TASK_STATE_TERMINATED) {
                    destroy_task(mgr->tasks[j].pid);
                }
            }
        }
    }
    for (int i = 0; i < mgr->size; i++) {
        tTaskStruct *t = &mgr->tasks[i];
        if (t->pid >= 0 && t->state == TASK_STATE_READY && (t->signals & TASK_SIG_TERM)) {
            t->signals &= ~TASK_SIG_TERM;
            if (t->pid > 0)
                terminate_task(t->pid, 0);
        }
    }

    if (cur >= 0 && mgr->tasks[cur].pid >= 0 && mgr->tasks[cur].state == TASK_STATE_READY) {
        int q = 1;
        if (g_sched->scheduling_algorithm == SCHEDULING_ALGORITHM_ROUND_ROBIN_WITH_PRIORITY ||
            g_sched->scheduling_algorithm == SCHEDULING_ALGORITHM_FAIR_SHARE_WITH_PRIORITY)
            q = mgr->tasks[cur].priority + 1;
        if (g_sched->task_runtime < q)
            return g_sched->current_task;
    }

    int next = -1;
    if (g_sched->scheduling_algorithm == SCHEDULING_ALGORITHM_ROUND_ROBIN ||
        g_sched->scheduling_algorithm == SCHEDULING_ALGORITHM_ROUND_ROBIN_WITH_PRIORITY) {
        int start = (last_idx >= 0 && last_idx < mgr->size) ? (last_idx + 1) % mgr->size : 0;
        for (int k = 0; k < mgr->size; k++) {
            int i = (start + k) % mgr->size;
            if (mgr->tasks[i].pid >= 0 && mgr->tasks[i].state == TASK_STATE_READY) {
                next = i;
                break;
            }
        }
    } else if (g_sched->scheduling_algorithm == SCHEDULING_ALGORITHM_RANDOM_WITH_PRIORITY) {
        int total = 0;
        for (int i = 0; i < mgr->size; i++) {
            if (mgr->tasks[i].pid >= 0 && mgr->tasks[i].state == TASK_STATE_READY)
                total += mgr->tasks[i].priority + 1;
        }
        if (total > 0) {
            int r = rand() % total;
            for (int i = 0; i < mgr->size; i++) {
                if (mgr->tasks[i].pid >= 0 && mgr->tasks[i].state == TASK_STATE_READY) {
                    r -= mgr->tasks[i].priority + 1;
                    if (r < 0) {
                        next = i;
                        break;
                    }
                }
            }
        }
    } else if (g_sched->scheduling_algorithm == SCHEDULING_ALGORITHM_FAIR_SHARE_WITH_PRIORITY) {
        int best_uid = -1;
        int32_t min_ticks = 0;
        for (int k = 1; k <= 256; k++) {
            int u = (last_uid + k) % 256;
            int has_ready = 0;
            for (int i = 0; i < mgr->size; i++) {
                if (mgr->tasks[i].pid >= 0 && mgr->tasks[i].state == TASK_STATE_READY && mgr->tasks[i].uid == u) {
                    has_ready = 1;
                    break;
                }
            }
            if (has_ready && (best_uid == -1 || user_ticks[u] < min_ticks)) {
                best_uid = u;
                min_ticks = user_ticks[u];
            }
        }
        if (best_uid != -1) {
            last_uid = best_uid;
            int prev = user_last_idx[best_uid];
            int start = (prev >= 0 && prev < mgr->size) ? (prev + 1) % mgr->size : 0;
            for (int k = 0; k < mgr->size; k++) {
                int i = (start + k) % mgr->size;
                if (mgr->tasks[i].pid >= 0 && mgr->tasks[i].state == TASK_STATE_READY && mgr->tasks[i].uid == best_uid) {
                    user_last_idx[best_uid] = i;
                    next = i;
                    break;
                }
            }
        }
    }

    if (next < 0) {
        g_sched->task_runtime = 0;
        g_sched->current_task = -1;
        return -1;
    }

    if (mgr->tasks[next].pid != g_sched->current_task)
        g_sched->task_runtime = 0;
    last_idx = next;
    g_sched->current_task = mgr->tasks[next].pid;
    return g_sched->current_task;
}
