/* Guarded calls into the game: a fault (access violation, illegal instruction, ...) in game code
 * or in a read of game memory comes back as its exception code instead of ending the process.
 * Rust cannot catch Windows structured exceptions itself, so these few lines are C (MSVC __try).
 * Each guard wraps only the game call or the copy: no Rust frames sit between __try and the fault.
 * From VarIable Weather Everywhere (GPL-3.0-or-later), with the entity handle call added. */
#include <windows.h>
#include <string.h>

typedef struct {
    unsigned long long *args;
    unsigned long long *ret;
    int argc;
    int retc;
} sl_native_ctx;

typedef void (*sl_handler)(sl_native_ctx *);

/* Calls a script command's handler. 0, or the exception code it raised. */
int sl_call_native(void *handler, sl_native_ctx *ctx) {
    __try {
        ((sl_handler)handler)(ctx);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return (int)GetExceptionCode();
    }
}

/* Copies n bytes from game memory. 0, or the exception code (the destination is then zeroed). */
int sl_read(void *dst, const void *src, size_t n) {
    __try {
        memcpy(dst, src, n);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        memset(dst, 0, n);
        return (int)GetExceptionCode();
    }
}

/* The game's own lookup of an entity's script handle: void(entity, out16, mode). Mode 0 only looks
 * it up (mode 2 makes one, which ViceHook saw fill one of the game's pools). 0, or the exception code. */
int sl_entity_handle(void *fn, unsigned long long entity, unsigned long long *out2) {
    __declspec(align(16)) unsigned long long h[2] = {0, 0};
    __try {
        ((void (*)(unsigned long long, unsigned long long *, int))fn)(entity, h, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out2[0] = 0;
        out2[1] = 0;
        return (int)GetExceptionCode();
    }
    out2[0] = h[0];
    out2[1] = h[1];
    return 0;
}
