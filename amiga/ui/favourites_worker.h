#ifndef ALF_FAVOURITES_WORKER_H
#define ALF_FAVOURITES_WORKER_H
#include "alf_preferences.h"
struct IOStdReq;
int alf_favourites_worker_start(struct IOStdReq *boot);
int alf_favourites_worker_ready(void);
int alf_favourites_worker_submit(const struct alf_preferences_job *job);
/* Returns 1 with a completed result, 0 while starting/idle/busy, -1 if unavailable. */
int alf_favourites_worker_poll(int *result);
#endif
