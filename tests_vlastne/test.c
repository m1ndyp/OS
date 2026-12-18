#include <stdio.h>
#include <string.h>
#include "task.h"
#include "scheduler.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("  FAIL riadok %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static tTaskStruct storage[256];

static const tTaskStruct *t(tPid pid) {
    const tTaskMgr *m = get_taskMgr();
    for (int i = 0; i < m->size; i++) if (m->tasks[i].pid == pid) return &m->tasks[i];
    return NULL;
}

static void setup(uint8_t size, tScheduler *s) {
    tTaskMgr mgr = { storage, size };
    static tTaskMgr g; g = mgr;
    init_scheduler(s);
    CHECK(init_taskMgr(&g) == 0);
}

static void test_task_mgr(void) {
    printf("task manager\n");
    destroy_taskMgr(); destroy_scheduler();
    CHECK(get_taskMgr() == NULL);
    CHECK(create_task(0, 0, 0) == -3);
    CHECK(terminate_task(1, 0) == -3);
    CHECK(destroy_task(1) == -3);
    CHECK(send_signal(0, 1) == -3);
    CHECK(block_task(0) == -3);
    CHECK(unblock_task(0) == -3);
    CHECK(init_taskMgr(NULL) == -1);
    tTaskMgr bad = { storage, 0 }; CHECK(init_taskMgr(&bad) == -1);
    tTaskMgr bad2 = { NULL, 5 }; CHECK(init_taskMgr(&bad2) == -1);

    tScheduler s = { .seed = 1, .scheduling_algorithm = SCHEDULING_ALGORITHM_ROUND_ROBIN };
    setup(3, &s);
    CHECK(t(0) && t(0)->ppid == -1 && t(0)->uid == 0 && t(0)->priority == 0);
    CHECK(create_task(16, 0, 0) == -2);
    CHECK(create_task(0, -1, 0) == -2);
    CHECK(create_task(0, 7, 0) == -4);
    tPid a = create_task(5, 0, 3); CHECK(a > 0);
    tPid b = create_task(1, a, 4); CHECK(b > 0 && b != a);
    CHECK(create_task(0, 0, 0) == -1);
    CHECK(t(b)->ppid == a && t(b)->uid == 4 && t(b)->priority == 1 && t(b)->state == TASK_STATE_READY);
    CHECK(terminate_task(0, 0) == -1);
    CHECK(terminate_task(b, 42) == 0);
    CHECK(t(b)->state == TASK_STATE_TERMINATED && t(b)->exit_code == 42);
    CHECK(t(a)->signals & TASK_SIG_CHILD);
    CHECK(terminate_task(b, 1) == -1);
    CHECK(send_signal(b, TASK_SIG_TERM) == -1);
    CHECK(block_task(b) == -1);
    CHECK(create_task(0, b, 0) == -4);
    CHECK(destroy_task(b) == 0);
    CHECK(t(b) == NULL);
    CHECK(destroy_task(0) == -1);
    CHECK(destroy_task(b) == -1);
    tPid c = create_task(0, 0, 0); CHECK(c > 0 && c != a);
    CHECK(block_task(c) == 0 && t(c)->state == TASK_STATE_BLOCKED);
    CHECK(unblock_task(c) == 0 && t(c)->state == TASK_STATE_READY);
}

static void test_pid_wrap(void) {
    printf("PID dookola (40000 krat create/destroy)\n");
    tScheduler s = { .seed = 1, .scheduling_algorithm = SCHEDULING_ALGORITHM_ROUND_ROBIN };
    setup(4, &s);
    tPid keep = create_task(0, 0, 0);
    int ok = 1;
    for (int i = 0; i < 40000; i++) {
        tPid p = create_task(0, 0, 0);
        if (p <= 0 || p == keep) { ok = 0; break; }
        destroy_task(p);
    }
    CHECK(ok);
}

static void test_rr(void) {
    printf("round robin\n");
    tScheduler s = { .seed = 1, .scheduling_algorithm = SCHEDULING_ALGORITHM_ROUND_ROBIN };
    setup(5, &s);
    CHECK(s.total_runtime == -1 && s.current_task == -1);
    tPid a = create_task(3, 0, 0), b = create_task(7, 0, 0);
    tPid seq[6]; for (int i = 0; i < 6; i++) seq[i] = schedule();
    CHECK(seq[0] == 0 && seq[1] == a && seq[2] == b && seq[3] == 0 && seq[4] == a && seq[5] == b);
    CHECK(s.total_runtime == 5);
    CHECK(t(0)->runtime == 2 && t(a)->runtime == 2 && t(b)->runtime == 1);
    block_task(0);
    CHECK(schedule() == a && schedule() == b && schedule() == a);
    block_task(a); block_task(b);
    CHECK(schedule() == -1 && s.current_task == -1);
    unblock_task(b);
    CHECK(schedule() == b && schedule() == b && s.task_runtime == 1);
}

static void test_rr_prio(void) {
    printf("round robin s prioritou\n");
    tScheduler s = { .seed = 1, .scheduling_algorithm = SCHEDULING_ALGORITHM_ROUND_ROBIN_WITH_PRIORITY };
    setup(5, &s);
    tPid a = create_task(2, 0, 0);
    char buf[64] = {0}; int n = 0;
    for (int i = 0; i < 9; i++) { tPid p = schedule(); buf[n++] = p == 0 ? '0' : 'a'; }
    printf("  sekvencia: %s (cakam 0aaa0aaa0)\n", buf);
    CHECK(strcmp(buf, "0aaa0aaa0") == 0);
    setup(5, &s); a = create_task(4, 0, 0); tPid b = create_task(0, 0, 0);
    block_task(0);
    CHECK(schedule() == a); CHECK(schedule() == a);
    block_task(a);
    CHECK(schedule() == b);
}

static void test_signals(void) {
    printf("signaly\n");
    tScheduler s = { .seed = 1, .scheduling_algorithm = SCHEDULING_ALGORITHM_ROUND_ROBIN };
    setup(6, &s);
    tPid a = create_task(0, 0, 0), b = create_task(0, a, 0), c = create_task(0, a, 0);
    schedule();
    CHECK(send_signal(b, TASK_SIG_TERM) == 0);
    schedule();
    CHECK(t(b) && t(b)->state == TASK_STATE_TERMINATED);
    CHECK(t(a)->signals & TASK_SIG_CHILD);
    schedule();
    CHECK(t(b) == NULL);
    CHECK(t(c) && t(c)->state == TASK_STATE_READY);
    CHECK(send_signal(0, TASK_SIG_TERM) == 0);
    schedule();
    CHECK(t(0) && t(0)->state == TASK_STATE_READY && t(0)->signals == 0);
    block_task(c); send_signal(c, TASK_SIG_TERM); schedule();
    CHECK(t(c)->state == TASK_STATE_BLOCKED);
    unblock_task(c); schedule();
    CHECK(t(c)->state == TASK_STATE_TERMINATED);
    for (int i = 0; i < 20; i++) CHECK(schedule() != c);
}

static void test_lottery(void) {
    printf("lotteria\n");
    tScheduler s = { .seed = 1234, .scheduling_algorithm = SCHEDULING_ALGORITHM_RANDOM_WITH_PRIORITY };
    setup(5, &s);
    tPid a = create_task(3, 0, 0);
    int cnt0 = 0, cnta = 0;
    tPid first[20];
    for (int i = 0; i < 50000; i++) { tPid p = schedule(); if (i < 20) first[i] = p; if (p == 0) cnt0++; else if (p == a) cnta++; }
    printf("  task0=%d a=%d pomer=%.2f (cakam ~4)\n", cnt0, cnta, (double)cnta / cnt0);
    CHECK(cnta > 3.7 * cnt0 && cnta < 4.3 * cnt0);
    setup(5, &s); create_task(3, 0, 0);
    int same = 1; for (int i = 0; i < 20; i++) if (schedule() != first[i]) same = 0;
    CHECK(same);
}

static void test_fair_share(void) {
    printf("fair share\n");
    tScheduler s = { .seed = 1, .scheduling_algorithm = SCHEDULING_ALGORITHM_FAIR_SHARE_WITH_PRIORITY };
    setup(10, &s);
    block_task(0);
    tPid a1 = create_task(0, 0, 1), a2 = create_task(1, 0, 1), a3 = create_task(3, 0, 1);
    tPid b1 = create_task(15, 0, 2);
    int u1 = 0, u2 = 0, ca1 = 0, ca2 = 0, ca3 = 0;
    for (int i = 0; i < 32000; i++) {
        tPid p = schedule();
        if (p == a1) { u1++; ca1++; } else if (p == a2) { u1++; ca2++; } else if (p == a3) { u1++; ca3++; } else if (p == b1) u2++;
    }
    printf("  user1=%d user2=%d | v ramci user1: a1=%d a2=%d a3=%d (cakam 1:2:4)\n", u1, u2, ca1, ca2, ca3);
    CHECK(u1 > 0.95 * u2 && u1 < 1.05 * u2);
    CHECK(ca2 > 1.8 * ca1 && ca2 < 2.2 * ca1 && ca3 > 3.6 * ca1 && ca3 < 4.4 * ca1);
    setup(10, &s); block_task(0);
    tPid x = create_task(2, 0, 5);
    tPid y = create_task(2, 0, 6);
    char buf[32] = {0};
    for (int i = 0; i < 12; i++) { tPid p = schedule(); buf[i] = p == x ? 'x' : p == y ? 'y' : '?'; }
    printf("  dvaja pouzivatelia, priorita 2: %s (cakam xxxyyyxxxyyy)\n", buf);
    CHECK(strcmp(buf, "xxxyyyxxxyyy") == 0);
}

int main(void) {
    test_task_mgr();
    test_pid_wrap();
    test_rr();
    test_rr_prio();
    test_signals();
    test_lottery();
    test_fair_share();
    printf(failures ? "\n%d CHYB\n" : "\nVSETKO OK\n", failures);
    return failures != 0;
}
