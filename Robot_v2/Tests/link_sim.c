/* T034: link simulator for the PC.
 *
 * It runs the REAL firmware code of the bench link (parser, sessions,
 * control, reply text: robot_link_service.c and what it uses) with a fake
 * UART board and fake motor hardware. The bench tool can talk to it instead
 * of a real board:
 *   python Robot_v2/Tools/motor_bench.py --sim <path of link_sim> self-test --no-motor-power
 *
 * How it works: every line read from the standard input is one group of
 * received bytes. For each line the simulator runs one 10 ms control cycle
 * and writes the sent reply lines to the standard output.
 * Time only moves when a line comes in (10 ms per line), so the 500 ms lease
 * is not checked in real time here.
 *
 * This is a test program only. It is never part of the firmware.
 */
#include "control_test_adapter.h"
#include "fake_link_board.h"
#include "robot_link_service.h"

#include <stdio.h>
#include <string.h>

/* A fixed boot ID, so test runs can be repeated exactly. */
#define SIM_BOOT_ID "5151515151515151515151515151515A"

static RobotLinkService service;
static ControlTestRig rig;

/* Encoders that never get a sample: telemetry shows them as not yet valid. */
static RobotEncoder left_encoder;
static RobotEncoder right_encoder;

int main(void)
{
    char line[1024];
    uint32_t now_ms = 1000u;

    fake_link_board_reset();
    control_test_init(&rig);
    (void)control_test_ready(&rig);
    robot_encoder_init(&left_encoder, 32u, 1, false, false);
    robot_encoder_init(&right_encoder, 16u, -1, false, false);
    robot_link_service_init(&service, SIM_BOOT_ID);

    while (fgets(line, sizeof(line), stdin) != NULL) {
        fake_link_board_receive_text(line, now_ms);
        robot_link_service_cycle(&service, &rig.control, &left_encoder, &right_encoder, now_ms);

        /* Every line, telemetry included, in sending order. */
        for (uint32_t i = 0u; i < fake_link_board_all_count(); ++i) {
            fputs(fake_link_board_all(i), stdout);
        }
        fflush(stdout);
        fake_link_board_clear_sent();

        now_ms = now_ms + 10u;
    }
    return 0;
}
