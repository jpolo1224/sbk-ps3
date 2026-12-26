// The list of commands for the sound chip. For now it is only read to its end.
#include "ps3_runtime.h"
void ax_run(uint32_t list, uint32_t bytes) {
    static unsigned said;
    if (said < 3 && inRam(list, bytes)) { said++; ps3_log("[sound] a list at %08x, %u bytes:", unsigned(list), unsigned(bytes)); for (unsigned i = 0; i < bytes && i < 160; i += 2) ps3_log(" %04x", unsigned(at<uint16_t>(list + i))); ps3_log("\n"); }
}
