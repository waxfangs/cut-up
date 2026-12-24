/* CUT-UP - the page with the cutting sheets (see send.h). FOSSIL's, made smaller: one small thread per connection, nothing kept open. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <time.h>
#include <ifaddrs.h>
#include "send.h"
#include "log.h"

#define MAX_CONN 16
#define CHUNK (64 * 1024)
#define MOST 400

static char code[6], shown[64];
static int lfd = -1, port, running;
static int quit;      /* told to several threads */
#define QUIT __atomic_load_n(&quit, __ATOMIC_ACQUIRE)
static pthread_t listener;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static int fds[MAX_CONN], nconn;           /* open connections, so stopping can cut them off */
static int nsent;

static int put(int fd, const void *p, size_t n)
{
    const char *s = p;
    while (n) {
        ssize_t w = send(fd, s, n, MSG_NOSIGNAL);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0 || QUIT) return 0;
        s += w; n -= (size_t)w;
    }
    return 1;
}
static void reply(int fd, int status, const char *body, size_t n)
{
    char h[300];
    int k = snprintf(h, sizeof(h), "HTTP/1.1 %d %s\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %zu\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                     status, status == 200 ? "OK" : status == 403 ? "Forbidden" : "Not Found", n);
    if (put(fd, h, (size_t)k)) put(fd, body, n);
}
static void say_no(int fd, int status, const char *s) { reply(fd, status, s, strlen(s)); }

/* ---- what there is ---- the size is read from the picture itself: 300 dots to the inch. Its first note says how it goes together */
typedef struct { char name[64], note[200]; float w, h; long long size; int64_t when; } One;
static int newest(const void *a, const void *b) { const One *x = a, *y = b; int s = !strcmp(y->name, shown) - !strcmp(x->name, shown); return s ? s : y->when > x->when ? 1 : y->when < x->when ? -1 : strcmp(x->name, y->name); }
static int safe(const char *n) { size_t l = strlen(n); return l > 4 && l < 60 && strspn(n, "abcdefghijklmnopqrstuvwxyz0123456789-") == l - 4 && !strcmp(n + l - 4, ".png"); }
static uint32_t be(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static int everything(One *o)
{
    int n = 0; DIR *d = opendir("CUT"); struct dirent *e;
    while (d && (e = readdir(d)) && n < MOST) {
        if (!safe(e->d_name)) continue;
        char p[90]; struct stat sb; uint8_t b[320]; snprintf(p, sizeof(p), "CUT/%s", e->d_name);
        FILE *f = fopen(p, "rb"); if (!f) continue;
        size_t got = fread(b, 1, sizeof(b), f); int ok = got > 60 && !memcmp(b, "\211PNG", 4) && !fstat(fileno(f), &sb); fclose(f); if (!ok) continue;
        One *x = &o[n++]; memset(x, 0, sizeof(*x)); snprintf(x->name, sizeof(x->name), "%s", e->d_name); x->w = be(b + 16) / 300.f; x->h = be(b + 20) / 300.f; x->size = sb.st_size; x->when = sb.st_mtime;
        uint32_t l = be(b + 33); if (!memcmp(b + 37, "tEXtComment", 12) && l > 8 && l - 8 < sizeof(x->note) && 49 + l - 8 <= got) memcpy(x->note, b + 49, l - 8);
    }
    if (d) closedir(d);
    qsort(o, (size_t)n, sizeof(One), newest);
    return n;
}

static const char HEAD[] =
"<!doctype html><html lang=en><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>CUT-UP: cut out</title><style>"
"*{box-sizing:border-box}body{margin:0;background:#ece8de;color:#1c1a20;font:18px/1.5 system-ui,sans-serif}main{max-width:1040px;margin:0 auto;padding:28px 22px 70px}"
"h1,h2{font-family:Impact,Haettenschweiler,'Arial Narrow Bold',sans-serif;font-weight:400;text-transform:uppercase;line-height:1.05;margin:0}h1{font-size:64px;color:#e2452a}h2{font-size:36px}p{margin:8px 0}"
"article{display:grid;grid-template-columns:minmax(0,5fr) minmax(0,6fr);gap:28px;margin-top:30px;background:#fff;border:4px solid #1c1a20;padding:22px}article img{width:100%;max-height:640px;object-fit:contain;background:#a9c4c6;padding:12px}"
".go{display:inline-block;background:#e2452a;color:#fff;font-weight:700;text-decoration:none;padding:14px 24px;font-size:21px;margin:10px 0}a:focus-visible{outline:3px solid #2f4f8f;outline-offset:3px}ol{padding-left:22px;margin:10px 0}li{margin:7px 0}mark{background:#e9a62f;padding:1px 7px;font-weight:700;white-space:nowrap}"
"@media(max-width:700px){article{grid-template-columns:1fr}h1{font-size:50px}}</style></head><body><main><h1>Cut out.</h1>";

static void page(int fd)
{
    One *o = malloc(sizeof(One) * MOST); if (!o) return;
    int n = everything(o); size_t cap = sizeof(HEAD) + 3000 + (size_t)n * 1900, k = 0; char *b = malloc(cap);
    if (!b) { free(o); return; }
#define ADD(...) do { if (k < cap) k += (size_t)snprintf(b + k, cap - k, __VA_ARGS__); } while (0)
    ADD("%s", HEAD);
    if (!n) ADD("<p>No sheets yet. Press Y on somebody's poster.</p>");
    for (int i = 0; i < n; i++) {
        char t[64]; snprintf(t, sizeof(t), "%.*s", (int)strlen(o[i].name) - 4, o[i].name); char *q = t + strspn(t, "0123456789"); if (*q == '-') q++; for (char *c = q; *c; c++) if (*c == '-') *c = ' ';
        int st = strstr(o[i].name, "-stickers.png") != NULL;
        ADD("<article><img %ssrc='show/%s' alt='The pieces for %s'><div><h2>%s</h2><a class=go href='get/%s'>Get this sheet</a>", i ? "loading=lazy " : "", o[i].name, q, q, o[i].name);
        ADD("<ol><li>In Design Space: New Project, Upload, choose the sheet, then <b>Print Then Cut</b>.</li><li>Set the width to <mark>%.2f in</mark>. The height becomes %.2f in by itself.</li><li>Make It. Print at 100%% on letter size, %s. Leave Bleed on.</li><li>%s</li></ol>", o[i].w, o[i].h, st ? "matte white sticker paper" : "matte white cardstock", st ? "Choose a sticker paper setting, so it cuts the sticker but not the backing. Then put the print on the mat and let the machine cut." : "Choose a cardstock setting. Then put the print on the mat and let the machine cut.");
        if (o[i].note[0]) ADD("<p>%s</p>", o[i].note);
        ADD("</div></article>");
    }
    ADD("</main></body></html>");
    reply(fd, 200, b, k < cap ? k : cap - 1);
    free(b); free(o);
}
static void give(int fd, const char *name, int get)
{
    char p[90], h[400]; struct stat sb; snprintf(p, sizeof(p), "CUT/%s", name);
    int f = open(p, O_RDONLY | O_CLOEXEC);
    if (f < 0 || fstat(f, &sb)) { if (f >= 0) close(f); say_no(fd, 404, "That sheet isn't there."); return; }
    int k = snprintf(h, sizeof(h), "HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nContent-Length: %lld\r\n%s%s%sCache-Control: no-store\r\nConnection: close\r\n\r\n", (long long)sb.st_size, get ? "Content-Disposition: attachment; filename=\"" : "", get ? name : "", get ? "\"\r\n" : "");
    char *buf = malloc(CHUNK); long long left = sb.st_size; int ok = buf && put(fd, h, (size_t)k);
    while (ok && left) { ssize_t r = read(f, buf, left < CHUNK ? (size_t)left : CHUNK); if (r < 0 && errno == EINTR) continue; if (r <= 0) { ok = 0; break; } ok = put(fd, buf, (size_t)r); left -= r; }
    free(buf); close(f);
    if (get) { nlog("send: %s %s", name, ok ? "went out" : "didn't get there whole"); if (ok) { pthread_mutex_lock(&mu); nsent++; pthread_mutex_unlock(&mu); } }
}

static void *serve(void *arg)
{
    int fd = (int)(long)arg, n = 0;
    struct timeval tv = { 20, 0 };         /* a phone that walks away doesn't hold things forever */
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    char h[8192], *end = NULL;
    while (n < (int)sizeof(h) - 1 && !end) {
        ssize_t r = recv(fd, h + n, sizeof(h) - 1 - (size_t)n, 0);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        n += (int)r; h[n] = 0;
        end = strstr(h, "\r\n\r\n");
    }
    char way[8] = "", what[200] = "";
    if (end && sscanf(h, "%7s %199s", way, what) == 2 && !strcmp(way, "GET")) {
        char *q = strchr(what, '?');
        if (q) *q = 0;
        if (what[0] != '/' || strncasecmp(what + 1, code, 5) || (what[6] && what[6] != '/')) say_no(fd, 403, "Look at the address on the Brick again.");
        else if (!what[6]) {               /* so the links on the page work */
            char r[120]; int k = snprintf(r, sizeof(r), "HTTP/1.1 302 Found\r\nLocation: /%s/\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", code);
            put(fd, r, (size_t)k);
        } else if (!what[7]) { page(fd); }
        else if (!strncmp(what + 7, "show/", 5) && safe(what + 12)) give(fd, what + 12, 0);
        else if (!strncmp(what + 7, "get/", 4) && safe(what + 11)) give(fd, what + 11, 1);
        else say_no(fd, 404, "Nothing here.");
    } else if (end) say_no(fd, 404, "Nothing here.");
    pthread_mutex_lock(&mu);
    for (int i = 0; i < MAX_CONN; i++) if (fds[i] == fd) { fds[i] = -1; nconn--; break; }
    pthread_mutex_unlock(&mu);
    close(fd);
    return NULL;
}

static void *listen_loop(void *arg)
{
    (void)arg;
    while (!QUIT) {
        struct pollfd p = { lfd, POLLIN, 0 };
        if (poll(&p, 1, 200) <= 0) continue;
        int fd = accept(lfd, NULL, NULL), slot = -1;
        if (fd < 0) continue;
        fcntl(fd, F_SETFD, FD_CLOEXEC);
        pthread_mutex_lock(&mu);
        for (int i = 0; i < MAX_CONN && slot < 0; i++) if (fds[i] < 0) slot = i;
        if (slot >= 0) { fds[slot] = fd; nconn++; }
        pthread_mutex_unlock(&mu);
        if (slot < 0) { close(fd); continue; }
        pthread_t t; pthread_attr_t a;
        pthread_attr_init(&a);
        pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
        pthread_attr_setstacksize(&a, 1024 * 1024);
        if (pthread_create(&t, &a, serve, (void *)(long)fd)) { nlog("send: no thread for a visitor"); pthread_mutex_lock(&mu); fds[slot] = -1; nconn--; pthread_mutex_unlock(&mu); close(fd); }
        pthread_attr_destroy(&a);
    }
    return NULL;
}

/* the five letters are made once and kept, so the address can be saved as a bookmark */
static void letters(void)
{
    static const char abc[] = "abcdefghjkmnpqrstuvwxyz";    /* no i, l, o: easy to read off the screen */
    FILE *f = fopen("send-code.txt", "r");
    char t[8] = "";
    int ok = f && fscanf(f, "%7s", t) == 1 && strlen(t) == 5 && strspn(t, abc) == 5;
    if (f) fclose(f);
    if (ok) { memcpy(code, t, 6); return; }
    unsigned char r[5] = { 0 };
    int u = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (u < 0 || read(u, r, 5) != 5) { struct timeval tv; gettimeofday(&tv, NULL); srand((unsigned)(tv.tv_usec ^ getpid())); for (int i = 0; i < 5; i++) r[i] = (unsigned char)rand(); }
    if (u >= 0) close(u);
    for (int i = 0; i < 5; i++) code[i] = abc[r[i] % 23];
    code[5] = 0;
    if ((f = fopen("send-code.txt", "w"))) { fprintf(f, "%s\n", code); fclose(f); }
}

void send_show(const char *file) { pthread_mutex_lock(&mu); snprintf(shown, sizeof(shown), "%s", file); pthread_mutex_unlock(&mu); }
int send_start(void)
{
    if (running) return 1;
    nsent = 0;
    for (int i = 0; i < MAX_CONN; i++) fds[i] = -1;
    nconn = 0;
    if (!code[0]) letters();
    lfd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (lfd < 0) { nlog("send: no network"); return 0; }
    int one = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    for (port = 8080; port < 8090; port++) {
        struct sockaddr_in a = { 0 };
        a.sin_family = AF_INET; a.sin_port = htons((unsigned short)port); a.sin_addr.s_addr = htonl(INADDR_ANY);
        if (bind(lfd, (struct sockaddr *)&a, sizeof(a)) == 0) break;
    }
    __atomic_store_n(&quit, 0, __ATOMIC_RELEASE);
    if (port == 8090 || listen(lfd, 16) || pthread_create(&listener, NULL, listen_loop, NULL)) { close(lfd); lfd = -1; nlog("send: the page couldn't start"); return 0; }
    running = 1;
    nlog("send: page on port %d", port);
    return 1;
}

void send_stop(void)
{
    if (!running) return;
    __atomic_store_n(&quit, 1, __ATOMIC_RELEASE);
    pthread_join(listener, NULL);
    close(lfd); lfd = -1;
    pthread_mutex_lock(&mu);
    for (int i = 0; i < MAX_CONN; i++) if (fds[i] >= 0) shutdown(fds[i], SHUT_RDWR);
    pthread_mutex_unlock(&mu);
    for (int i = 0; i < 200; i++) {
        pthread_mutex_lock(&mu); int n = nconn; pthread_mutex_unlock(&mu);
        if (!n) break;
        usleep(10000);
    }
    running = 0;
}

const char *send_url(double now)
{
    static char url[64];
    static double at = -10;
    if (now - at < 2) return url;
    at = now;
    struct ifaddrs *all, *i;
    char ip[INET_ADDRSTRLEN] = "", wifi[INET_ADDRSTRLEN] = "";
    if (getifaddrs(&all) == 0) {
        for (i = all; i; i = i->ifa_next) {
            if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET) continue;
            if (!(i->ifa_flags & IFF_UP) || !(i->ifa_flags & IFF_RUNNING) || (i->ifa_flags & IFF_LOOPBACK)) continue;
            struct in_addr in = ((struct sockaddr_in *)i->ifa_addr)->sin_addr;
            if (ntohl(in.s_addr) >> 16 == 0xa9fe) continue;          /* 169.254: no real address yet */
            inet_ntop(AF_INET, &in, !strncmp(i->ifa_name, "wl", 2) ? wifi : ip, INET_ADDRSTRLEN);
        }
        freeifaddrs(all);
    }
    const char *use = wifi[0] ? wifi : ip;
    if (use[0]) snprintf(url, sizeof(url), "http://%s:%d/%s", use, port, code);
    else url[0] = 0;
    return url;
}

int send_count(void) { pthread_mutex_lock(&mu); int n = nsent; pthread_mutex_unlock(&mu); return n; }
