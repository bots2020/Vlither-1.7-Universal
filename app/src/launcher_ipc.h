#ifndef VLITHER_LAUNCHER_IPC_H
#define VLITHER_LAUNCHER_IPC_H

/* Reserved process exit codes; only 181 is evidence for renderer fallback. */
#define VLITHER_EXIT_GRAPHICS_INIT 181
#define VLITHER_EXIT_RESOURCE 182

#ifdef __cplusplus
extern "C" {
#endif
void vl_launcher_initialize(int argc, char **argv);
int vl_launcher_is_managed(void);
void vl_launcher_ready(void);
void vl_launcher_close(void);
#ifdef __cplusplus
}
#endif

#endif
