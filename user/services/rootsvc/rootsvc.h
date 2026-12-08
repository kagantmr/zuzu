#ifndef ROOTSVC_H
#define ROOTSVC_H

#include <zuzu/types.h>
#include <zuzu/bootinfo.h>

/* Set once by main() before any service thread is spawned. */
extern const BootInfo *g_bootinfo;
extern Handle g_nsvc_port;

void DevsvcMain(void *arg);
void NsvcMain(void *arg);
Handle NsvcInit(void);

#endif
