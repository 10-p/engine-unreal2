/* The RoQ decoder exists only as an MSVC static library (roq.lib) in the source drop. These entry points
   keep the engine's movie code linkable without it: no movie opens. */
#include <stdio.h>
#include "roq.h"

void roq_init(void) {}
void roq_cleanup(void) {}
roq_info *roq_open(char *fname) { (void)fname; return NULL; }
void roq_close(roq_info *ri) { (void)ri; }
int roq_read_frame(roq_info *ri) { (void)ri; return 0; }
int roq_read_audio(roq_info *ri) { (void)ri; return 0; }
