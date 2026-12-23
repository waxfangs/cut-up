/* the camera part with a pretend one: picks 1280x720, falls back when it can't, survives unplugging */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include "../cam.h"
#include "../log.h"
#include "fakecam_ctl.h"
#define MJ V4L2_PIX_FMT_MJPEG
#define YU V4L2_PIX_FMT_YUYV
static int fails;
#define CHECK(c, m) do { int ok_ = (c); printf("%s  %s\n", ok_ ? "ok  " : "FAIL", m); if (!ok_) fails++; } while (0)
static CamInfo I(void) { CamInfo i; cam_info(&i); return i; }
static int frames(double s) { int n = 0; const uint8_t *p; for (int k = 0; k < s * 100; k++) { if (cam_frame(&p)) n++; usleep(10000); } return n; }
static void away(int n) { fake_unplug(n); cam_want(0, 0); for (int k = 0; k < 300 && I().found; k++) usleep(10000); }
int main(void)
{
    nlog_open("camtest-log.txt");
    CHECK(cam_start(960, 720), "starts");
    cam_want(1, 0);
    CHECK(frames(1) == 0 && !I().found, "no camera, no pictures");
    FakeCam hd = { .name = "HD Cam", .mode = { { MJ, 1920, 1080, 30 }, { MJ, 1280, 720, 30 }, { MJ, 640, 480, 30 }, { YU, 640, 480, 30 }, { YU, 1280, 720, 10 } }, .nmodes = 5 };
    fake_plug(0, &hd);
    CHECK(frames(4) > 20, "an HD camera gives pictures");
    printf("      %s\n", I().mode);
    CHECK(strstr(I().mode, "1280 x 720") && strstr(I().mode, "MJPEG"), "and 1280x720 MJPEG is chosen");
    away(0); CHECK(!I().found, "unplugged: gone");
    fake_plug(0, &hd); cam_want(1, 0);
    CHECK(frames(4) > 20, "plugged back in: pictures again");
    away(0);
    FakeCam vga = { .name = "Old Cam", .mode = { { YU, 640, 480, 30 }, { YU, 320, 240, 30 } }, .nmodes = 2 };
    fake_plug(1, &vga); cam_want(1, 0);
    CHECK(frames(4) > 20 && strstr(I().mode, "640 x 480"), "an old camera: 640x480");
    away(1);
    cam_stop();
    printf(fails ? "%d failed\n" : "all fine\n", fails);
    return fails != 0;
}
