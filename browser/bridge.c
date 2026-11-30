
#define main native_main
#include "../src/server.c"
#undef main
static unsigned char inbox[CAP], outbox[CAP];
static Client demo = {.fd = 0, .in = inbox, .out = outbox};
static unsigned sweep;
void lab_reset(void) {
  for (unsigned i = 0; i < BUCKETS; i++)
    while (table[i])
      erase(&table[i]);
  demo.used = demo.queued = demo.sent = 0;
  demo.closing = demo.eof = 0;
}
int lab_run(const unsigned char *p, int n, int fragment) {
  if (n < 0 || (size_t)n > CAP - demo.used)
    return -1;
  (void)fragment;
  memcpy(demo.in + demo.used, p, (size_t)n);
  demo.used += (size_t)n;
  while (demo.used && !demo.closing) {
    Arg args[16];
    int argc = 0, used = parse(demo.in, demo.used, args, &argc);
    if (used < 0) {
      text(&demo, "-ERR malformed RESP\r\n");
      demo.used = 0;
      break;
    }
    if (!used)
      break;
    if (command(&demo, args, argc))
      return -1;
    memmove(demo.in, demo.in + used, demo.used - (size_t)used);
    demo.used -= (size_t)used;
  }
  return (int)demo.queued;
}
unsigned char *lab_output(void) { return demo.out; }
void lab_clear_output(void) { demo.queued = demo.sent = 0; }
int lab_pending(void) { return (int)demo.used; }
void lab_tick(void) {
  for (int i = 0; i < 32; i++) {
    expire(sweep);
    sweep = (sweep + 1) % BUCKETS;
  }
}
