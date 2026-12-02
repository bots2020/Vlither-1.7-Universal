#ifndef VLITHER_RESOURCE_PATHS_H
#define VLITHER_RESOURCE_PATHS_H
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Anchor all relative resource paths to the executable directory on Windows.
   This also covers third-party loaders that accept only relative char paths. */
int vlither_paths_init(void);
void vlither_log_init(void);
void vlither_resource_error(const char *message);
FILE *vlither_settings_open(int write_mode);

#ifdef __cplusplus
}
#endif
#endif
