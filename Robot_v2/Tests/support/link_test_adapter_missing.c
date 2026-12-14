#include "link_test_adapter.h"

/* Explicit RED-stage placeholder for T027. There is no parser and no CRC here.
 * T029 adds the real parser and an adapter that wraps it. */
bool link_test_adapter_available(void)
{
    return false;
}

uint32_t link_test_crc32(const void *data, size_t length)
{
    (void)data;
    (void)length;
    return 0u;
}

void link_test_parser_init(LinkTestParser *parser)
{
    (void)parser;
}

bool link_test_receive_byte(LinkTestParser *parser, uint8_t byte, uint32_t now_ms,
                            LinkTestFrame *frame)
{
    (void)parser;
    (void)byte;
    (void)now_ms;
    (void)frame;
    return false;
}
