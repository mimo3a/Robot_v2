#ifndef ROBOT_LOAD_MEASURE_H
#define ROBOT_LOAD_MEASURE_H

/* TEST IMAGE ONLY (ROBOT_LOAD_MEASURE=1, task T043).
 * Motor power must be physically disconnected.
 *
 * This module measures how much time and memory the real firmware uses on the
 * board. The control code itself is the same as in the normal image.
 * All results are in one variable, loadMeasure. Read it with the debugger.
 *
 * Read loadMeasure.verdict first:
 *   ROBOT_LM_RUNNING - too early, less than 10 s were measured
 *   ROBOT_LM_PASS    - no limit was broken
 *   ROBOT_LM_FAIL    - loadMeasure.problems shows which limits were broken
 *
 * Guide: Tests/target/LOAD_MEASURE.md */

#include "robot_link_service.h"

#include <stdbool.h>
#include <stdint.h>

#if !defined(ROBOT_LOAD_MEASURE) || ROBOT_LOAD_MEASURE != 1
#error "Load measurement requires a separate ROBOT_LOAD_MEASURE=1 test image."
#endif

/* Limits from plan.md and motor-link.md. */
#define ROBOT_LM_MAX_WORK_US 2000u
#define ROBOT_LM_MAX_SAMPLE_GAP_MS 20u
#define ROBOT_LM_MAX_TELEMETRY_GAP_MS 200u
#define ROBOT_LM_MIN_STACK_FREE_PERCENT 25u
#define ROBOT_LM_MIN_HEAP_FREE_BYTES 2048u

/* Memory is checked once per second: 100 cycles of 10 ms. */
#define ROBOT_LM_MEMORY_CHECK_CYCLES 100u
/* No PASS before 10 s: 1000 cycles of 10 ms. */
#define ROBOT_LM_MIN_CYCLES 1000u

/* Four tasks run now: motorTask, defaultTask, the idle task and the timer task.
 * There is room for more, so a new task cannot be missed. */
#define ROBOT_LM_MAX_TASKS 8u

/* The newest broken lines are kept as text, so we can see what is wrong in them. */
#define ROBOT_LM_BAD_LINES_KEPT 4u
#define ROBOT_LM_BAD_LINE_CHARS 80u     /* A HELLO line has 50 characters. */

typedef enum {
    ROBOT_LM_RUNNING = 0,
    ROBOT_LM_PASS = 1,
    ROBOT_LM_FAIL = 2
} RobotLoadVerdict;

/* One bit for each broken limit. The debugger shows the names. */
typedef enum {
    ROBOT_LM_OK = 0,
    ROBOT_LM_WORK_TOO_LONG = 1,       /* One cycle worked longer than 2 ms. */
    ROBOT_LM_SAMPLE_GAP = 2,          /* More than 20 ms between encoder samples. */
    ROBOT_LM_TELEMETRY_GAP = 4,       /* More than 200 ms between telemetry sets. */
    ROBOT_LM_UART_LOSS = 8,           /* Received bytes were lost or damaged. */
    ROBOT_LM_FRAMES_LOST = 16,        /* A command was refused or an ACK did not fit. */
    ROBOT_LM_STACK_LOW = 32,          /* A task has less than 25 % of its stack free. */
    ROBOT_LM_HEAP_LOW = 64,           /* Less than 2048 bytes of the RTOS heap are free. */
    ROBOT_LM_TASK_UNKNOWN = 128       /* A task without a known stack size, or too many. */
} RobotLoadProblem;

typedef struct {
    const char *name;
    uint32_t stack_bytes;       /* Whole stack. 0 means: size not known. */
    uint32_t min_free_bytes;    /* Smallest free part since the start. */
    uint32_t min_free_percent;  /* The same as percent of the whole stack. */
} RobotLoadTask;

typedef struct {
    RobotLoadTask task[ROBOT_LM_MAX_TASKS];
    uint32_t task_count;        /* 0 means: the tasks could not be read. */
    uint32_t heap_free_bytes;
    uint32_t heap_min_free_bytes;   /* Smallest value since the start. */
} RobotLoadMemory;

typedef struct {
    RobotLoadVerdict verdict;
    RobotLoadProblem problems;

    uint32_t cycles;                /* Measured control cycles. */
    uint32_t period_min_us;         /* Time between two cycle starts; goal 10000. */
    uint32_t period_max_us;
    uint32_t work_max_us;           /* Longest work in one cycle, interrupts included. */
    uint32_t work_over_limit_count; /* Cycles that worked longer than 2 ms. */
    uint32_t sample_gap_max_ms;     /* Longest time between two encoder samples. */

    uint32_t telemetry_sets;        /* Telemetry sets put into the send queue. */
    uint32_t telemetry_gap_max_ms;  /* Longest time between two of them. */
    uint32_t telemetry_waits;       /* A set waited for room in the queue. No fault. */

    uint32_t rx_overflows;          /* Received bytes lost: the queue was full. */
    uint32_t uart_errors;
    uint32_t rx_bytes;              /* All bytes taken from the receive queue. */
    uint32_t rx_lines;              /* All lines, good and broken. */
    uint32_t bad_lines;             /* Lines the parser refused (wrong CRC or format). */
    uint32_t frames_refused;        /* Commands refused: more than 4 waited in one cycle. */
    uint32_t replies_dropped;       /* ACKs that did not fit into the send queue. */
    uint32_t extra_replies_dropped; /* OFFER/OPENED above 1000 bytes/s. No fault. */

    RobotLoadMemory memory;

    /* The newest broken lines. Number bad_lines - 1 is the newest one; its place is
     * (bad_lines - 1) % ROBOT_LM_BAD_LINES_KEPT. Too long lines are cut. */
    char bad_line[ROBOT_LM_BAD_LINES_KEPT][ROBOT_LM_BAD_LINE_CHARS];

    /* Work values of this module. */
    uint32_t cycle_start_count;
    bool have_cycle_start;
    uint32_t last_telemetry_ms;
    char line[ROBOT_LM_BAD_LINE_CHARS]; /* The line that is arriving now. */
    uint32_t line_length;
    bool line_ended;                    /* LF came, the parser result is not known yet. */
} RobotLoadMeasure;

extern volatile RobotLoadMeasure loadMeasure;

/* Forget everything. The board starts with an empty record on its own;
 * the PC tests call this before each test. */
void robot_load_measure_reset(void);

/* Call at the start of the work of one cycle, right after the task wakes up. */
void robot_load_measure_cycle_begin(void);

/* Call at the end of the work of one cycle, after the watchdog refresh. */
void robot_load_measure_cycle_end(uint32_t sample_gap_ms, const RobotLinkService *service);

/* Call for every received byte, before the parser gets it. */
void robot_load_measure_byte(uint8_t byte);

/* Call when the parser accepted the line that just ended. */
void robot_load_measure_good_line(void);

/* Board functions. robot_load_measure_stm32.c has the real ones.
 * The PC tests have their own. */
uint32_t robot_lm_port_cycle_count(void);   /* CPU cycle counter; it wraps to 0. */
uint32_t robot_lm_port_cycles_per_us(void);
uint32_t robot_lm_port_rx_overflows(void);
uint32_t robot_lm_port_uart_errors(void);
void robot_lm_port_read_memory(RobotLoadMemory *memory);

#endif
