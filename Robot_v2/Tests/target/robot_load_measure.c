#include "robot_load_measure.h"

#include <string.h>

/* Load measurement (T043). See robot_load_measure.h.
 * Portable code: no HAL, no registers and no RTOS calls, so the PC can test it. */

/* volatile: the debugger reads it while the program runs. Only motorTask writes it. */
volatile RobotLoadMeasure loadMeasure;

static void add_problem(RobotLoadProblem problem)
{
    loadMeasure.problems = (RobotLoadProblem)((uint32_t)loadMeasure.problems | (uint32_t)problem);
}

void robot_load_measure_reset(void)
{
    memset((void *)&loadMeasure, 0, sizeof(loadMeasure));
}

void robot_load_measure_cycle_begin(void)
{
    uint32_t now = robot_lm_port_cycle_count();

    if (loadMeasure.have_cycle_start) {
        /* Unsigned subtraction is also right when the counter went past its end. */
        uint32_t period_us = (now - loadMeasure.cycle_start_count) / robot_lm_port_cycles_per_us();

        if (loadMeasure.period_min_us == 0u || period_us < loadMeasure.period_min_us) {
            loadMeasure.period_min_us = period_us;
        }
        if (period_us > loadMeasure.period_max_us) {
            loadMeasure.period_max_us = period_us;
        }
    }

    loadMeasure.cycle_start_count = now;
    loadMeasure.have_cycle_start = true;
}

static void check_work_time(void)
{
    uint32_t work_cycles = robot_lm_port_cycle_count() - loadMeasure.cycle_start_count;
    uint32_t limit_cycles = ROBOT_LM_MAX_WORK_US * robot_lm_port_cycles_per_us();
    uint32_t work_us = work_cycles / robot_lm_port_cycles_per_us();

    if (work_us > loadMeasure.work_max_us) {
        loadMeasure.work_max_us = work_us;
    }
    if (work_cycles > limit_cycles) {
        loadMeasure.work_over_limit_count = loadMeasure.work_over_limit_count + 1u;
        add_problem(ROBOT_LM_WORK_TOO_LONG);
    }
}

static void check_sample_gap(uint32_t sample_gap_ms)
{
    if (sample_gap_ms > loadMeasure.sample_gap_max_ms) {
        loadMeasure.sample_gap_max_ms = sample_gap_ms;
    }
    if (sample_gap_ms > ROBOT_LM_MAX_SAMPLE_GAP_MS) {
        add_problem(ROBOT_LM_SAMPLE_GAP);
    }
}

static void check_telemetry(const RobotLinkService *service)
{
    uint32_t gap_ms;

    loadMeasure.telemetry_waits = service->telemetry_waits;
    if (!service->telemetry_sent_once) {
        return;
    }
    if (loadMeasure.telemetry_sets == 0u) {
        /* The first set: there is no earlier one to compare with. */
        loadMeasure.telemetry_sets = 1u;
        loadMeasure.last_telemetry_ms = service->telemetry_sent_ms;
        return;
    }

    gap_ms = service->telemetry_sent_ms - loadMeasure.last_telemetry_ms;
    if (gap_ms == 0u) {
        return; /* No new set in this cycle. */
    }
    loadMeasure.telemetry_sets = loadMeasure.telemetry_sets + 1u;
    loadMeasure.last_telemetry_ms = service->telemetry_sent_ms;

    if (gap_ms > loadMeasure.telemetry_gap_max_ms) {
        loadMeasure.telemetry_gap_max_ms = gap_ms;
    }
    if (gap_ms > ROBOT_LM_MAX_TELEMETRY_GAP_MS) {
        add_problem(ROBOT_LM_TELEMETRY_GAP);
    }
}

static void start_new_line(void)
{
    loadMeasure.line_length = 0u;
    loadMeasure.line_ended = false;
}

/* The last line ended, but nobody called robot_load_measure_good_line().
 * So the parser refused it: count it and keep its text. */
static void keep_line_if_bad(void)
{
    uint32_t place;

    if (!loadMeasure.line_ended) {
        return;
    }
    place = loadMeasure.bad_lines % ROBOT_LM_BAD_LINES_KEPT;
    for (uint32_t i = 0u; i < loadMeasure.line_length; ++i) {
        loadMeasure.bad_line[place][i] = loadMeasure.line[i];
    }
    loadMeasure.bad_line[place][loadMeasure.line_length] = '\0';
    loadMeasure.bad_lines = loadMeasure.bad_lines + 1u;
    start_new_line();
}

void robot_load_measure_byte(uint8_t byte)
{
    keep_line_if_bad();
    loadMeasure.rx_bytes = loadMeasure.rx_bytes + 1u;

    if (byte == (uint8_t)'\n') {
        loadMeasure.rx_lines = loadMeasure.rx_lines + 1u;
        loadMeasure.line_ended = true;
        return;
    }
    /* One place stays free for the '\0' at the end of the text. */
    if (loadMeasure.line_length < ROBOT_LM_BAD_LINE_CHARS - 1u) {
        loadMeasure.line[loadMeasure.line_length] = (char)byte;
        loadMeasure.line_length = loadMeasure.line_length + 1u;
    }
}

void robot_load_measure_good_line(void)
{
    start_new_line();
}

static void check_link_losses(const RobotLinkService *service)
{
    loadMeasure.rx_overflows = robot_lm_port_rx_overflows();
    loadMeasure.uart_errors = robot_lm_port_uart_errors();
    if (loadMeasure.rx_overflows != 0u || loadMeasure.uart_errors != 0u
        || loadMeasure.bad_lines != 0u) {
        add_problem(ROBOT_LM_UART_LOSS);
    }

    loadMeasure.frames_refused = service->frames_refused;
    loadMeasure.replies_dropped = service->replies_dropped;
    if (loadMeasure.frames_refused != 0u || loadMeasure.replies_dropped != 0u) {
        add_problem(ROBOT_LM_FRAMES_LOST);
    }

    /* The link drops extra replies on purpose, so this is not a problem. */
    loadMeasure.extra_replies_dropped = service->extra_replies_dropped;
}

static void check_memory(void)
{
    RobotLoadMemory memory;

    memset(&memory, 0, sizeof(memory));
    robot_lm_port_read_memory(&memory);

    if (memory.task_count == 0u) {
        add_problem(ROBOT_LM_TASK_UNKNOWN);
    }
    for (uint32_t i = 0u; i < memory.task_count; ++i) {
        RobotLoadTask *task = &memory.task[i];

        if (task->stack_bytes == 0u) {
            add_problem(ROBOT_LM_TASK_UNKNOWN);
            continue;
        }
        task->min_free_percent = task->min_free_bytes * 100u / task->stack_bytes;
        if (task->min_free_percent < ROBOT_LM_MIN_STACK_FREE_PERCENT) {
            add_problem(ROBOT_LM_STACK_LOW);
        }
    }
    if (memory.heap_min_free_bytes < ROBOT_LM_MIN_HEAP_FREE_BYTES) {
        add_problem(ROBOT_LM_HEAP_LOW);
    }
    loadMeasure.memory = memory;
}

static void update_verdict(void)
{
    if (loadMeasure.problems != ROBOT_LM_OK) {
        loadMeasure.verdict = ROBOT_LM_FAIL;
    } else if (loadMeasure.cycles < ROBOT_LM_MIN_CYCLES) {
        loadMeasure.verdict = ROBOT_LM_RUNNING;
    } else {
        loadMeasure.verdict = ROBOT_LM_PASS;
    }
}

void robot_load_measure_cycle_end(uint32_t sample_gap_ms, const RobotLinkService *service)
{
    /* Stop the clock first. The checks below are not part of the normal firmware. */
    check_work_time();
    keep_line_if_bad();
    check_sample_gap(sample_gap_ms);
    check_telemetry(service);
    check_link_losses(service);

    loadMeasure.cycles = loadMeasure.cycles + 1u;
    if (loadMeasure.cycles % ROBOT_LM_MEMORY_CHECK_CYCLES == 0u) {
        check_memory();
    }
    update_verdict();
}
