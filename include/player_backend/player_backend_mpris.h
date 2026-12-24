#ifndef PLAYER_BACKEND_MPRIS_H
#define PLAYER_BACKEND_MPRIS_H

#include "player_backend.h"

PlayerBackend *mpris_backend_init(void);

/* Test injection: intercept the execvp call in mpris_spawn_stream.
 * If exec_hook is NULL the real execvp is called. When set, the hook
 * receives the exact argv that would be passed to execvp, and the test
 * can validate arguments without spawning a subprocess. The hook returns
 * 0 to indicate the spawn "succeeded" (the test verifies the args and
 * returns; the child is never actually forked). */
typedef int (*exec_hook_fn)(char *const argv[]);
void mpris_set_exec_hook(exec_hook_fn hook);

/* Test-only: expose mpris_spawn_stream for argument validation.
 * The exec_hook injection point avoids forking in tests. */
pid_t mpris_spawn_stream(const char *fmt, int *out_fd);

#endif
