#include "launcher_ipc.h"
#include <string.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
static HANDLE ready_event;
#endif

void vl_launcher_initialize(int argc, char **argv) {
#ifdef _WIN32
    static const char prefix[] = "--vlither-ready-event=";
    for (int i = 1; i < argc; ++i) {
        if (!strncmp(argv[i], prefix, sizeof(prefix) - 1)) {
            const char *name = argv[i] + sizeof(prefix) - 1;
            if (*name) ready_event = OpenEventA(EVENT_MODIFY_STATE, FALSE, name);
            if (!ready_event) fprintf(stderr, "Launcher IPC: nao foi possivel abrir o evento de prontidao.\n");
            break;
        }
    }
#else
    (void)argc; (void)argv;
#endif
}
int vl_launcher_is_managed(void) {
#ifdef _WIN32
    return ready_event != NULL;
#else
    return 0;
#endif
}
void vl_launcher_ready(void) {
#ifdef _WIN32
    if (ready_event) {
        if (!SetEvent(ready_event)) fprintf(stderr, "Launcher IPC: falha ao sinalizar prontidao.\n");
        CloseHandle(ready_event);
        ready_event = NULL;
    }
#endif
}
void vl_launcher_close(void) {
#ifdef _WIN32
    if (ready_event) CloseHandle(ready_event);
    ready_event = NULL;
#endif
}
