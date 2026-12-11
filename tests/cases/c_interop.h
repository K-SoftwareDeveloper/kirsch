// tests/cases/c_interop.kirsch が使う C のヘッダ（`import cpp "c_interop.h"`）。
#pragma once
#include <stdint.h>
typedef enum Mode { MODE_A = 1, MODE_B = 2 } Mode;
typedef struct Event { Mode mode; float pos[2]; const char* name; void (*on)(int); } Event;
typedef int (*Callback)(Mode mode, int value);
static Callback g_cb;
static inline void set_callback(Callback cb) { g_cb = cb; }
static inline int fire(int value) { return g_cb ? g_cb(MODE_B, value) : -1; }
static inline float event_sum(const Event* e) { return e->pos[0] + e->pos[1] + (float)e->mode; }
static inline void call_on(const Event* e) { if (e->on) e->on(7); }
#define LIMIT 100
#define VERSION_NAME "v1"
typedef struct Pair { int a; int b; } Pair;
static inline int pair_sum(Pair p) { return p.a + p.b; }
typedef struct Tagged { Mode kind; int value; } Tagged;
static inline int tagged_kind(const Tagged* t) { return (int)t->kind; }
