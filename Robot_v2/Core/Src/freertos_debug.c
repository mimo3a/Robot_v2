/* Debug support only. The ST debugger lists the FreeRTOS tasks in VS Code.
 * For that it needs a symbol that this FreeRTOS version no longer has. */
#include "FreeRTOS.h"

const int uxTopUsedPriority __attribute__((used)) = configMAX_PRIORITIES - 1;
