// fluxgo.c
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

#define WIDTH 500
#define HEIGHT 44
#define PAD_X 10
#define PAD_Y 28
#define MAXBUF 512

static Display *dpy;
static int screen;
static Window win;
static GC gc;
static XFontStruct *fontinfo;
static char buf[MAXBUF];
static size_t len = 0;

static void redraw(void) {
    char line[MAXBUF + 3];
    int n = snprintf(line, sizeof(line), "> %s", buf);
    if (n < 0) n = 0;
    XClearWindow(dpy, win);
    XDrawString(dpy, win, gc, PAD_X, PAD_Y, line, n);
    XFlush(dpy);
}

static void trim(char *s) {
    size_t start = 0, end = strlen(s);
    while (start < end && isspace((unsigned char)s[start])) start++;
    while (end > start && isspace((unsigned char)s[end-1])) end--;
    if (start > 0) memmove(s, s + start, end - start);
    s[end - start] = '\0';
}

static void run_command(const char *cmd) {
    pid_t pid = fork();
    if (pid == 0) {
        int devnull = open("/dev/null", O_RDWR);
        if (devnull != -1) {
            dup2(devnull, 0);
            dup2(devnull, 1);
            dup2(devnull, 2);
            if (devnull > 2) close(devnull);
        }
        setsid();
        execl("/bin/sh", "sh", "-c", cmd, NULL);
        _exit(0);
    }
}

static void handle_key(XKeyEvent *kev) {
    KeySym ksym;
    char keybuf[32];
    int n = XLookupString(kev, keybuf, sizeof(keybuf), &ksym, NULL);

    switch (ksym) {
        case XK_Return:
        case XK_KP_Enter:
            buf[len] = '\0';
            trim(buf);
            if (buf[0]) run_command(buf);
            XCloseDisplay(dpy);
        exit(0);
        case XK_Escape:
            XCloseDisplay(dpy);
            exit(0);
        case XK_BackSpace:
            if (len > 0) {
                len--;
                buf[len] = '\0';
            }
            redraw();
            return;
    }

    if (n > 0) {
        for (int i = 0; i < n; i++) {
            unsigned char c = (unsigned char)keybuf[i];
            if (isprint(c) && len < MAXBUF - 1) {
                buf[len++] = (char)c;
                buf[len] = '\0';
            }
        }
        redraw();
    }
}

static void center_window(void) {
    int sw = DisplayWidth(dpy, screen);
    int sh = DisplayHeight(dpy, screen);
    int x = (sw - WIDTH) / 2;
    int y = (sh - HEIGHT) / 3;
    XMoveResizeWindow(dpy, win, x, y, WIDTH, HEIGHT);
}

int main(void) {
    XEvent ev;
    XSizeHints hints = {0};

    signal(SIGCHLD, SIG_IGN);

    dpy = XOpenDisplay(NULL);
    if (!dpy) return 1;

    screen = DefaultScreen(dpy);

    win = XCreateSimpleWindow(dpy, RootWindow(dpy, screen),
                              0, 0, WIDTH, HEIGHT, 1,
                              WhitePixel(dpy, screen), BlackPixel(dpy, screen));

    XStoreName(dpy, win, "fluxgo");
    XSelectInput(dpy, win, ExposureMask | KeyPressMask);

    hints.flags = PSize | PMinSize | PMaxSize;
    hints.min_width = hints.max_width = hints.base_width = WIDTH;
    hints.min_height = hints.max_height = hints.base_height = HEIGHT;
    XSetWMNormalHints(dpy, win, &hints);

    center_window();

    gc = XCreateGC(dpy, win, 0, NULL);
    XSetForeground(dpy, gc, WhitePixel(dpy, screen));

    fontinfo = XLoadQueryFont(dpy, "fixed");
    if (fontinfo) XSetFont(dpy, gc, fontinfo->fid);

    XMapRaised(dpy, win);

    do {
        XNextEvent(dpy, &ev);
    } while (ev.type != Expose && ev.type != MapNotify);

    XSetInputFocus(dpy, win, RevertToParent, CurrentTime);
    redraw();

    for (;;) {
        XNextEvent(dpy, &ev);
        if (ev.type == Expose) redraw();
        else if (ev.type == KeyPress) handle_key(&ev.xkey);
    }

    return 0;
}
