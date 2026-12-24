/* PC tests for the load measurement test image (T043).
 * They run the real robot_load_measure.c with a pretend clock and pretend memory.
 * Real times and real memory can only be measured on the board. */
#include "robot_load_measure.h"

#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "line %d: %s\n", __LINE__, #c); return 1; } } while (0)

#define CYCLES_PER_US 168u

/* The pretend board. */
static uint32_t cpu_count;
static uint32_t rx_overflows;
static uint32_t uart_errors;
static RobotLoadMemory memory;
static RobotLinkService service;

uint32_t robot_lm_port_cycle_count(void) { return cpu_count; }
uint32_t robot_lm_port_cycles_per_us(void) { return CYCLES_PER_US; }
uint32_t robot_lm_port_rx_overflows(void) { return rx_overflows; }
uint32_t robot_lm_port_uart_errors(void) { return uart_errors; }
void robot_lm_port_read_memory(RobotLoadMemory *result) { *result = memory; }

static void start(void)
{
    cpu_count = 0u;
    rx_overflows = 0u;
    uart_errors = 0u;
    memset(&service, 0, sizeof(service));
    memset(&memory, 0, sizeof(memory));
    memory.task_count = 1u;
    memory.task[0].name = "motorTask";
    memory.task[0].stack_bytes = 2048u;
    memory.task[0].min_free_bytes = 1024u;
    memory.heap_free_bytes = 9000u;
    memory.heap_min_free_bytes = 9000u;
    robot_load_measure_reset();
}

/* One 10 ms cycle that works for work_us. */
static void cycle(uint32_t work_us, uint32_t sample_gap_ms)
{
    robot_load_measure_cycle_begin();
    cpu_count = cpu_count + work_us * CYCLES_PER_US;
    robot_load_measure_cycle_end(sample_gap_ms, &service);
    cpu_count = cpu_count + (10000u - work_us) * CYCLES_PER_US;
}

static void healthy_cycles(uint32_t count)
{
    for (uint32_t i = 0u; i < count; ++i) {
        cycle(300u, 10u);
    }
}

static int healthy_run_passes(void)
{
    start();
    healthy_cycles(ROBOT_LM_MIN_CYCLES - 1u);
    CHECK(loadMeasure.verdict == ROBOT_LM_RUNNING);
    healthy_cycles(1u);
    CHECK(loadMeasure.verdict == ROBOT_LM_PASS);
    CHECK(loadMeasure.problems == ROBOT_LM_OK);
    CHECK(loadMeasure.cycles == ROBOT_LM_MIN_CYCLES);
    CHECK(loadMeasure.period_min_us == 10000u);
    CHECK(loadMeasure.period_max_us == 10000u);
    CHECK(loadMeasure.work_max_us == 300u);
    CHECK(loadMeasure.sample_gap_max_ms == 10u);
    return 0;
}

static int work_time_limit(void)
{
    start();
    cycle(2000u, 10u); /* exactly 2 ms is allowed */
    CHECK(loadMeasure.problems == ROBOT_LM_OK);

    /* One CPU cycle more is too long, although it is still 2000 whole us. */
    robot_load_measure_cycle_begin();
    cpu_count = cpu_count + 2000u * CYCLES_PER_US + 1u;
    robot_load_measure_cycle_end(10u, &service);
    CHECK(loadMeasure.problems == ROBOT_LM_WORK_TOO_LONG);
    CHECK(loadMeasure.work_over_limit_count == 1u);
    CHECK(loadMeasure.verdict == ROBOT_LM_FAIL);
    return 0;
}

static int counter_wrap(void)
{
    start();
    cpu_count = UINT32_MAX - 100u; /* the counter goes past its end during the work */
    cycle(300u, 10u);
    cycle(300u, 10u);
    CHECK(loadMeasure.work_max_us == 300u);
    CHECK(loadMeasure.period_max_us == 10000u);
    return 0;
}

static int sample_gap_limit(void)
{
    start();
    cycle(300u, 20u);
    CHECK(loadMeasure.problems == ROBOT_LM_OK);
    cycle(300u, 21u);
    CHECK(loadMeasure.problems == ROBOT_LM_SAMPLE_GAP);
    CHECK(loadMeasure.sample_gap_max_ms == 21u);
    return 0;
}

static int telemetry_gap_limit(void)
{
    start();
    healthy_cycles(50u); /* no set yet: nothing to compare */
    CHECK(loadMeasure.telemetry_sets == 0u);

    service.telemetry_sent_once = true;
    service.telemetry_sent_ms = 500u;
    healthy_cycles(5u); /* one set, seen in five cycles, counts once */
    CHECK(loadMeasure.telemetry_sets == 1u);
    CHECK(loadMeasure.telemetry_gap_max_ms == 0u);

    service.telemetry_sent_ms = 700u;
    healthy_cycles(5u);
    CHECK(loadMeasure.telemetry_sets == 2u);
    CHECK(loadMeasure.telemetry_gap_max_ms == 200u);
    CHECK(loadMeasure.problems == ROBOT_LM_OK);

    service.telemetry_sent_ms = 910u;
    healthy_cycles(1u);
    CHECK(loadMeasure.problems == ROBOT_LM_TELEMETRY_GAP);
    return 0;
}

static int link_losses(void)
{
    start();
    rx_overflows = 1u;
    healthy_cycles(1u);
    CHECK(loadMeasure.problems == ROBOT_LM_UART_LOSS);

    start();
    uart_errors = 1u;
    healthy_cycles(1u);
    CHECK(loadMeasure.problems == ROBOT_LM_UART_LOSS);

    start();
    service.frames_refused = 1u;
    healthy_cycles(1u);
    CHECK(loadMeasure.problems == ROBOT_LM_FRAMES_LOST);

    start();
    service.replies_dropped = 1u;
    healthy_cycles(1u);
    CHECK(loadMeasure.problems == ROBOT_LM_FRAMES_LOST);

    /* These two are shown, but they are normal under load. */
    start();
    service.extra_replies_dropped = 7u;
    service.telemetry_waits = 3u;
    healthy_cycles(1u);
    CHECK(loadMeasure.problems == ROBOT_LM_OK);
    CHECK(loadMeasure.extra_replies_dropped == 7u);
    CHECK(loadMeasure.telemetry_waits == 3u);
    return 0;
}

/* Send text the way the link service does. The test says if the parser takes it. */
static void receive_line(const char *text, bool parser_takes_it)
{
    for (size_t i = 0u; i < strlen(text); ++i) {
        robot_load_measure_byte((uint8_t)text[i]);
    }
    robot_load_measure_byte((uint8_t)'\n');
    if (parser_takes_it) {
        robot_load_measure_good_line();
    }
}

static int bad_lines(void)
{
    char long_line[201];

    start();
    receive_line("good one", true);
    healthy_cycles(1u);
    CHECK(loadMeasure.rx_bytes == 9u);
    CHECK(loadMeasure.rx_lines == 1u);
    CHECK(loadMeasure.bad_lines == 0u);
    CHECK(loadMeasure.problems == ROBOT_LM_OK);

    /* A broken line right before a good one. Only the broken one is kept. */
    receive_line("broken", false);
    receive_line("good two", true);
    healthy_cycles(1u);
    CHECK(loadMeasure.rx_lines == 3u);
    CHECK(loadMeasure.bad_lines == 1u);
    CHECK(strcmp((const char *)loadMeasure.bad_line[0], "broken") == 0);
    CHECK(loadMeasure.problems == ROBOT_LM_UART_LOSS);

    /* A broken line at the end of a cycle. A too long line is cut. */
    memset(long_line, 'x', sizeof(long_line) - 1u);
    long_line[sizeof(long_line) - 1u] = '\0';
    receive_line(long_line, false);
    healthy_cycles(1u);
    CHECK(loadMeasure.bad_lines == 2u);
    CHECK(strlen((const char *)loadMeasure.bad_line[1]) == ROBOT_LM_BAD_LINE_CHARS - 1u);

    /* The fifth broken line replaces the first one. */
    receive_line("three", false);
    receive_line("four", false);
    receive_line("five", false);
    healthy_cycles(1u);
    CHECK(loadMeasure.bad_lines == 5u);
    CHECK(strcmp((const char *)loadMeasure.bad_line[0], "five") == 0);
    return 0;
}

static int memory_limits(void)
{
    start();
    memory.task[0].min_free_bytes = 512u;      /* exactly 25 % */
    memory.heap_min_free_bytes = 2048u;        /* exactly 2 KiB */
    healthy_cycles(ROBOT_LM_MEMORY_CHECK_CYCLES);
    CHECK(loadMeasure.problems == ROBOT_LM_OK);
    CHECK(loadMeasure.memory.task[0].min_free_percent == 25u);

    start();
    memory.task[0].min_free_bytes = 508u;
    healthy_cycles(ROBOT_LM_MEMORY_CHECK_CYCLES);
    CHECK(loadMeasure.problems == ROBOT_LM_STACK_LOW);

    start();
    memory.heap_min_free_bytes = 2047u;
    healthy_cycles(ROBOT_LM_MEMORY_CHECK_CYCLES);
    CHECK(loadMeasure.problems == ROBOT_LM_HEAP_LOW);
    return 0;
}

static int unknown_tasks(void)
{
    start();
    memory.task[0].stack_bytes = 0u; /* a new task that nobody added to the list */
    healthy_cycles(ROBOT_LM_MEMORY_CHECK_CYCLES);
    CHECK(loadMeasure.problems == ROBOT_LM_TASK_UNKNOWN);

    start();
    memory.task_count = 0u; /* the tasks could not be read */
    healthy_cycles(ROBOT_LM_MEMORY_CHECK_CYCLES);
    CHECK(loadMeasure.problems == ROBOT_LM_TASK_UNKNOWN);
    return 0;
}

static int problem_is_kept(void)
{
    start();
    cycle(2500u, 10u);
    healthy_cycles(ROBOT_LM_MIN_CYCLES);
    CHECK(loadMeasure.verdict == ROBOT_LM_FAIL);
    CHECK(loadMeasure.problems == ROBOT_LM_WORK_TOO_LONG);
    CHECK(loadMeasure.work_max_us == 2500u);
    return 0;
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        int (*run)(void);
    } tests[] = {
        {"healthy_run_passes", healthy_run_passes},
        {"work_time_limit", work_time_limit},
        {"counter_wrap", counter_wrap},
        {"sample_gap_limit", sample_gap_limit},
        {"telemetry_gap_limit", telemetry_gap_limit},
        {"link_losses", link_losses},
        {"bad_lines", bad_lines},
        {"memory_limits", memory_limits},
        {"unknown_tasks", unknown_tasks},
        {"problem_is_kept", problem_is_kept},
    };

    if (argc != 2) {
        return 2;
    }
    for (size_t i = 0u; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        if (strcmp(argv[1], tests[i].name) == 0) {
            return tests[i].run();
        }
    }
    fprintf(stderr, "unknown test: %s\n", argv[1]);
    return 2;
}
