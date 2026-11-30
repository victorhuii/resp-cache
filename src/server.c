#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#define CLIENTS 128
#define CAP 65536
#define BUCKETS 1024
#define MAXKEYS 4096
#define MEMORY (8 * 1024 * 1024)
typedef struct Entry {
  struct Entry *next;
  unsigned char *key, *value;
  size_t kl, vl;
  uint64_t expiry;
} Entry;
typedef struct {
  int fd;
  unsigned char *in, *out;
  size_t used, queued, sent;
  int closing, eof;
} Client;
typedef struct {
  const unsigned char *p;
  size_t n;
} Arg;
static Entry *table[BUCKETS];
static size_t keys, bytes;
static Client clients[CLIENTS];
static uint64_t now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}
static unsigned hash(const unsigned char *p, size_t n) {
  unsigned h = 2166136261u;
  while (n--)
    h = (h ^ *p++) * 16777619u;
  return h % BUCKETS;
}
static void erase(Entry **p) {
  Entry *e = *p;
  *p = e->next;
  bytes -= e->kl + e->vl;
  keys--;
  free(e->key);
  free(e->value);
  free(e);
}
static Entry **find(Arg key) {
  Entry **p = &table[hash(key.p, key.n)];
  uint64_t t = now();
  while (*p) {
    if ((*p)->expiry && (*p)->expiry <= t) {
      erase(p);
      continue;
    }
    if ((*p)->kl == key.n && !memcmp((*p)->key, key.p, key.n))
      break;
    p = &(*p)->next;
  }
  return p;
}
static void expire(unsigned bucket) {
  Entry **p = &table[bucket];
  uint64_t t = now();
  while (*p) {
    if ((*p)->expiry && (*p)->expiry <= t)
      erase(p);
    else
      p = &(*p)->next;
  }
}
static int enqueue(Client *c, const void *p, size_t n) {
  if (c->sent) {
    memmove(c->out, c->out + c->sent, c->queued - c->sent);
    c->queued -= c->sent;
    c->sent = 0;
  }
  if (n > CAP - c->queued)
    return -1;
  memcpy(c->out + c->queued, p, n);
  c->queued += n;
  return 0;
}
static int text(Client *c, const char *s) { return enqueue(c, s, strlen(s)); }
static int number(Client *c, long long v) {
  char b[64];
  snprintf(b, sizeof b, ":%lld\r\n", v);
  return text(c, b);
}
static int bulk(Client *c, const void *p, size_t n) {
  char b[64];
  snprintf(b, sizeof b, "$%zu\r\n", n);
  if (text(c, b) || enqueue(c, p, n))
    return -1;
  return text(c, "\r\n");
}
/* Strict bounded decimal parser. All command numbers are unsigned by this
 * subset. */
static int decimal(const unsigned char *s, size_t n, uint64_t *v) {
  if (!n)
    return -1;
  *v = 0;
  for (size_t i = 0; i < n; i++) {
    if (s[i] < '0' || s[i] > '9' || *v > (UINT64_MAX - (s[i] - '0')) / 10)
      return -1;
    *v = *v * 10 + (s[i] - '0');
  }
  return 0;
}
static int line(const unsigned char *b, size_t n, size_t *pos, uint64_t *v) {
  size_t start = *pos;
  for (size_t i = start; i + 1 < n; i++)
    if (b[i] == '\r' && b[i + 1] == '\n') {
      if (decimal(b + start, i - start, v))
        return -1;
      *pos = i + 2;
      return 1;
    }
  if (n - start > 20)
    return -1;
  return 0;
}
static int parse(const unsigned char *b, size_t n, Arg *args, int *argc) {
  if (!n)
    return 0;
  if (b[0] != '*')
    return -1;
  size_t p = 1;
  uint64_t count;
  int r = line(b, n, &p, &count);
  if (r <= 0)
    return r;
  if (!count || count > 16)
    return -1;
  for (uint64_t i = 0; i < count; i++) {
    if (p == n)
      return 0;
    if (b[p++] != '$')
      return -1;
    uint64_t len;
    r = line(b, n, &p, &len);
    if (r <= 0)
      return r;
    if (len > 16384)
      return -1;
    if (len + 2 > n - p)
      return 0;
    if (b[p + len] != '\r' || b[p + len + 1] != '\n')
      return -1;
    args[i] = (Arg){b + p, (size_t)len};
    p += (size_t)len + 2;
  }
  *argc = (int)count;
  return (int)p;
}
static int eq(Arg a, const char *s) {
  return a.n == strlen(s) && !strncasecmp((const char *)a.p, s, a.n);
}
static int command(Client *c, Arg *a, int n) {
  if (eq(a[0], "PING") && (n == 1 || n == 2))
    return n == 1 ? text(c, "+PONG\r\n") : bulk(c, a[1].p, a[1].n);
  if (eq(a[0], "ECHO") && n == 2)
    return bulk(c, a[1].p, a[1].n);
  if (eq(a[0], "QUIT") && n == 1) {
    c->closing = 1;
    return text(c, "+OK\r\n");
  }
  if (eq(a[0], "DBSIZE") && n == 1) {
    for (unsigned i = 0; i < BUCKETS; i++)
      expire(i);
    return number(c, (long long)keys);
  }
  if (n < 2)
    return text(c, "-ERR unknown command or wrong argument count\r\n");
  if (a[1].n > 1024)
    return text(c, "-ERR key too large\r\n");
  Entry **slot = find(a[1]);
  Entry *e = *slot;
  if (eq(a[0], "GET") && n == 2)
    return e ? bulk(c, e->value, e->vl) : text(c, "$-1\r\n");
  if (eq(a[0], "SET") && (n == 3 || n == 5)) {
    uint64_t expiry = 0;
    if (n == 5) {
      uint64_t ttl, mult = eq(a[3], "PX") ? 1 : eq(a[3], "EX") ? 1000 : 0;
      if (!mult || decimal(a[4].p, a[4].n, &ttl) || !ttl ||
          ttl > (uint64_t)LLONG_MAX / mult || ttl > (UINT64_MAX - now()) / mult)
        return text(c, "-ERR invalid expiry\r\n");
      expiry = now() + ttl * mult;
    }
    if ((!e && keys >= MAXKEYS) ||
        bytes - (e ? e->vl : 0) + a[2].n + (e ? 0 : a[1].n) > MEMORY)
      return text(c, "-OOM cache limit reached\r\n");
    unsigned char *value = malloc(a[2].n ? a[2].n : 1);
    if (!value)
      return text(c, "-OOM allocation failed\r\n");
    memcpy(value, a[2].p, a[2].n);
    if (!e) {
      e = calloc(1, sizeof *e);
      if (!e) {
        free(value);
        return text(c, "-OOM allocation failed\r\n");
      }
      e->key = malloc(a[1].n ? a[1].n : 1);
      if (!e->key) {
        free(value);
        free(e);
        return text(c, "-OOM allocation failed\r\n");
      }
      memcpy(e->key, a[1].p, a[1].n);
      e->kl = a[1].n;
      *slot = e;
      keys++;
      bytes += e->kl;
    } else {
      bytes -= e->vl;
      free(e->value);
    }
    e->value = value;
    e->vl = a[2].n;
    e->expiry = expiry;
    bytes += e->vl;
    return text(c, "+OK\r\n");
  }
  if ((eq(a[0], "DEL") || eq(a[0], "EXISTS")) && n >= 2) {
    int result = 0;
    for (int i = 1; i < n; i++) {
      slot = find(a[i]);
      if (*slot) {
        result++;
        if (eq(a[0], "DEL"))
          erase(slot);
      }
    }
    return number(c, result);
  }
  if (eq(a[0], "PTTL") && n == 2) {
    uint64_t t = now();
    return number(c, !e               ? -2
                     : !e->expiry     ? -1
                     : e->expiry <= t ? 0
                                      : (long long)(e->expiry - t));
  }
  if (eq(a[0], "EXPIRE") && n == 3) {
    uint64_t ttl;
    if (decimal(a[2].p, a[2].n, &ttl) || ttl > (uint64_t)LLONG_MAX / 1000 ||
        ttl > (UINT64_MAX - now()) / 1000)
      return text(c, "-ERR invalid expiry\r\n");
    if (!e)
      return number(c, 0);
    if (!ttl)
      erase(slot);
    else
      e->expiry = now() + ttl * 1000;
    return number(c, 1);
  }
  return text(c, "-ERR unknown command or wrong argument count\r\n");
}
static void drop(Client *c) {
  close(c->fd);
  free(c->in);
  free(c->out);
  memset(c, 0, sizeof *c);
  c->fd = -1;
}
static int nonblock(int fd) {
  return fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
}
int main(int argc, char **argv) {
  int port = 6379;
  if (argc > 2)
    return 2;
  if (argc == 2) {
    char *end;
    errno = 0;
    long value = strtol(argv[1], &end, 10);
    if (errno || !*argv[1] || *end || value < 0 || value > 65535)
      return 2;
    port = (int)value;
  }
  if (port < 0 || port > 65535)
    return 2;
  signal(SIGPIPE, SIG_IGN);
  for (int i = 0; i < CLIENTS; i++)
    clients[i].fd = -1;
  int server = socket(AF_INET, SOCK_STREAM, 0), one = 1;
  setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  struct sockaddr_in addr = {0};
  addr.sin_family = AF_INET;
  inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
  addr.sin_port = htons((unsigned short)port);
  if (bind(server, (struct sockaddr *)&addr, sizeof addr) ||
      listen(server, 128) || nonblock(server)) {
    perror("listen");
    return 1;
  }
  socklen_t sz = sizeof addr;
  getsockname(server, (struct sockaddr *)&addr, &sz);
  printf("LISTEN %u\n", ntohs(addr.sin_port));
  fflush(stdout);
  unsigned cursor = 0;
  for (;;) {
    struct pollfd pf[CLIENTS + 1];
    pf[0] = (struct pollfd){server, POLLIN, 0};
    for (int i = 0; i < CLIENTS; i++) {
      Client *c = &clients[i];
      pf[i + 1] = (struct pollfd){
          c->fd,
          (short)((!c->closing && !c->eof && c->queued - c->sent < CAP / 2
                       ? POLLIN
                       : 0) |
                  (c->queued > c->sent ? POLLOUT : 0)),
          0};
    }
    int result = poll(pf, CLIENTS + 1, 20);
    if (result < 0) {
      if (errno == EINTR)
        continue;
      break;
    }
    if (pf[0].revents & POLLIN)
      for (int budget = 0; budget < 32; budget++) {
        int fd = accept(server, NULL, NULL);
        if (fd < 0)
          break;
        int i;
        for (i = 0; i < CLIENTS && clients[i].fd >= 0; i++) {
        }
        if (i == CLIENTS || nonblock(fd)) {
          close(fd);
          continue;
        }
        Client *c = &clients[i];
        c->fd = fd;
        c->in = malloc(CAP);
        c->out = malloc(CAP);
        if (!c->in || !c->out)
          drop(c);
      }
    for (int i = 0; i < CLIENTS; i++) {
      Client *c = &clients[i];
      if (c->fd < 0)
        continue;
      short events = pf[i + 1].revents;
      if (events & (POLLERR | POLLNVAL)) {
        drop(c);
        continue;
      }
      if (events & POLLIN) {
        ssize_t n = recv(c->fd, c->in + c->used, CAP - c->used, 0);
        if (n > 0)
          c->used += (size_t)n;
        else if (n == 0)
          c->eof = 1;
        else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
          drop(c);
          continue;
        }
      }
      for (int budget = 0; budget < 16 && c->used &&
                           c->queued - c->sent < CAP / 2 && !c->closing;
           budget++) {
        Arg a[16];
        int count = 0, n = parse(c->in, c->used, a, &count);
        if (n < 0) {
          if (text(c, "-ERR malformed RESP\r\n")) {
            drop(c);
            break;
          }
          c->closing = 1;
          break;
        }
        if (!n) {
          if (c->used == CAP || c->eof) {
            text(c, "-ERR frame too large\r\n");
            c->closing = 1;
          }
          break;
        }
        if (command(c, a, count)) {
          drop(c);
          break;
        }
        memmove(c->in, c->in + n, c->used - (size_t)n);
        c->used -= (size_t)n;
      }
      if (c->fd < 0)
        continue;
      if (c->queued > c->sent && (events & POLLOUT)) {
        ssize_t n = send(c->fd, c->out + c->sent, c->queued - c->sent, 0);
        if (n > 0) {
          c->sent += (size_t)n;
          if (c->sent == c->queued)
            c->sent = c->queued = 0;
        } else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK &&
                   errno != EINTR) {
          drop(c);
          continue;
        }
      }
      if (c->eof && !c->used)
        c->closing = 1;
      if ((c->closing && c->queued == c->sent) ||
          ((events & POLLHUP) && !c->used && c->queued == c->sent))
        drop(c);
    }
    for (int i = 0; i < 32; i++) {
      expire(cursor);
      cursor = (cursor + 1) % BUCKETS;
    }
  }
  close(server);
  return 0;
}
