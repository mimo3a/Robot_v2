#include "link_test_adapter.h"

#include "robot_link.h"

#include <string.h>

/* T029 adapter: connects the T027 tests to the real parser in
 * Core/Src/robot_link.c. It only copies values between the test types and
 * the real types; it contains no parsing of its own. */

/* The real parser state must fit into the room the tests reserve. */
_Static_assert(sizeof(RobotLinkParser) <= sizeof(LinkTestParser),
               "LinkTestParser is too small for RobotLinkParser");

static RobotLinkParser *real_parser(LinkTestParser *parser)
{
    return (RobotLinkParser *)(void *)parser->storage;
}

bool link_test_adapter_available(void)
{
    return true;
}

uint32_t link_test_crc32(const void *data, size_t length)
{
    return robot_link_crc32(data, length);
}

void link_test_parser_init(LinkTestParser *parser)
{
    robot_link_parser_init(real_parser(parser));
}

/* Copy every field from the test frame into the real frame. */
static void to_real(const LinkTestFrame *test, RobotLinkFrame *real)
{
    real->command = (RobotLinkCommand)test->command;
    real->received_ms = test->received_ms;
    memcpy(real->boot_id, test->boot_id, sizeof(real->boot_id));
    memcpy(real->peer_id, test->peer_id, sizeof(real->peer_id));
    real->session = test->session;
    real->sequence = test->sequence;
    real->open_ticket = test->open_ticket;
    real->left_percent = test->left_percent;
    real->right_percent = test->right_percent;
}

/* Copy every field back from the real frame into the test frame. */
static void to_test(const RobotLinkFrame *real, LinkTestFrame *test)
{
    test->command = (LinkTestCommand)real->command;
    test->received_ms = real->received_ms;
    memcpy(test->boot_id, real->boot_id, sizeof(test->boot_id));
    memcpy(test->peer_id, real->peer_id, sizeof(test->peer_id));
    test->session = real->session;
    test->sequence = real->sequence;
    test->open_ticket = real->open_ticket;
    test->left_percent = real->left_percent;
    test->right_percent = real->right_percent;
}

bool link_test_receive_byte(LinkTestParser *parser, uint8_t byte, uint32_t now_ms,
                            LinkTestFrame *frame)
{
    RobotLinkFrame real_frame;

    /* Give the parser the current contents and always copy back what it
     * left there. If the parser changed the frame on a rejected byte,
     * the tests would see that change. */
    to_real(frame, &real_frame);
    bool done = robot_link_parse_byte(real_parser(parser), byte, now_ms, &real_frame);
    to_test(&real_frame, frame);
    return done;
}
