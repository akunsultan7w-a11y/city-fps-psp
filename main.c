
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <stdint.h>
#include <math.h>
#include "hand_idle.h"

PSP_MODULE_INFO("CityFPSPSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define W 480
#define H 272
#define STRIDE 512

static uint16_t screen[STRIDE * H]
__attribute__((aligned(16)));

static int world[16][16] = {
{1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
{1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
{1,0,1,1,0,0,0,1,1,1,0,0,1,0,0,1},
{1,0,1,0,0,0,0,0,0,1,0,0,1,0,0,1},
{1,0,1,0,0,1,1,0,0,1,0,0,1,0,0,1},
{1,0,0,0,0,1,0,0,0,0,0,0,0,0,0,1},
{1,0,1,1,0,1,0,1,1,1,0,1,1,0,0,1},
{1,0,0,0,0,0,0,0,0,0,0,0,1,0,0,1},
{1,0,1,1,1,0,1,1,0,1,1,0,1,0,0,1},
{1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
{1,0,1,0,1,1,0,1,1,0,1,1,0,1,0,1},
{1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
{1,0,1,1,0,1,1,0,1,1,0,1,1,0,0,1},
{1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
{1,0,0,1,1,0,0,1,1,0,0,1,1,0,0,1},
{1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
};

static float px = 3.5f;
static float py = 3.5f;
static float angle = 0.0f;

static int ammo = 12;
static int flash = 0;
static int reloadTime = 0;

static uint16_t rgb(int r, int g, int b) {
    return ((r >> 3) << 11) |
           ((g >> 2) << 5) |
           (b >> 3);
}

static void rect(int x, int y, int w, int h,
                 uint16_t color) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;

    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            screen[(y+j)*STRIDE+x+i] = color;
        }
    }
}

static int blocked(float x, float y) {
    int mx = (int)x;
    int my = (int)y;

    if (mx < 0 || mx >= 16 ||
        my < 0 || my >= 16)
        return 1;

    return world[my][mx] != 0;
}

/* Draw PNG hand and pistol */
static void draw_hand_idle(int x, int y) {
    for (int py = 0; py < HAND_IDLE_HEIGHT; py++) {
        for (int px = 0; px < HAND_IDLE_W; px++) {
            int pos = py * HAND_IDLE_W + px;

            int visible =
                (hand_idle_alpha[pos / 8] >> (pos % 8)) & 1;

            if (!visible) continue;

            int packed = hand_idle_pixels[pos / 2];

            int index = (pos & 1)
                ? (packed >> 4)
                : (packed & 15);

            int sx = x + px;
            int sy = y + py;

            if (sx >= 0 && sx < W &&
                sy >= 0 && sy < H) {
                screen[sy * STRIDE + sx] =
                    hand_idle_palette[index];
            }
        }
    }
}

static void render(void) {
    rect(0, 0, W, H / 2, rgb(55, 85, 115));
    rect(0, H / 2, W, H / 2, rgb(65, 65, 65));

    float dirX = cosf(angle);
    float dirY = sinf(angle);

    float planeX = -dirY * 0.66f;
    float planeY = dirX * 0.66f;

    for (int x = 0; x < W; x++) {
        float cameraX = 2.0f * x / (float)W - 1.0f;

        float rayX = dirX + planeX * cameraX;
        float rayY = dirY + planeY * cameraX;

        int mapX = (int)px;
        int mapY = (int)py;

        float deltaX = fabsf(1.0f / (rayX == 0 ? 0.0001f : rayX));
        float deltaY = fabsf(1.0f / (rayY == 0 ? 0.0001f : rayY));

        int stepX, stepY;
        float sideX, sideY;

        if (rayX < 0) {
            stepX = -1;
            sideX = (px - mapX) * deltaX;
        } else {
            stepX = 1;
            sideX = (mapX + 1.0f - px) * deltaX;
        }

        if (rayY < 0) {
            stepY = -1;
            sideY = (py - mapY) * deltaY;
        } else {
            stepY = 1;
            sideY = (mapY + 1.0f - py) * deltaY;
        }

        int hit = 0;
        int side = 0;

        while (!hit) {
            if (sideX < sideY) {
                sideX += deltaX;
                mapX += stepX;
                side = 0;
            } else {
                sideY += deltaY;
                mapY += stepY;
                side = 1;
            }

            if (mapX < 0 || mapX >= 16 ||
                mapY < 0 || mapY >= 16) {
                hit = 1;
            } else if (world[mapY][mapX]) {
                hit = 1;
            }
        }

        float distance = (side == 0)
            ? sideX - deltaX
            : sideY - deltaY;

        if (distance < 0.1f) distance = 0.1f;

        int lineHeight = (int)(H / distance);
        int start = -lineHeight / 2 + H / 2;
        int end = lineHeight / 2 + H / 2;

        if (start < 0) start = 0;
        if (end >= H) end = H - 1;

        int shade = (int)(180.0f / (1.0f + distance * 0.25f));

        if (side == 1) shade = shade * 3 / 4;
        if (shade > 180) shade = 180;
        if (shade < 25) shade = 25;

        uint16_t wallColor = rgb(shade, shade, shade + 10);

        for (int y = start; y <= end; y++) {
            screen[y * STRIDE + x] = wallColor;
        }
    }

    /* PNG pistol and hands */
    draw_hand_idle(120, 137);

    /* Shooting flash */
    if (flash > 0) {
        rect(220, 125, 40, 40, rgb(255, 210, 80));
        flash--;
    }

    /* Ammo indicator */
    for (int i = 0; i < ammo; i++) {
        rect(12 + i * 10, 12, 7, 12, rgb(230, 210, 80));
    }
}

int main(void) {
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    SceCtrlData pad;

    while (1) {
        sceCtrlReadBufferPositive(&pad, 1);

        if (pad.Buttons & PSP_CTRL_START)
            break;

        float move = 0.0f;
        float turn = 0.0f;

        if (pad.Buttons & PSP_CTRL_UP)
            move = 0.06f;

        if (pad.Buttons & PSP_CTRL_DOWN)
            move = -0.06f;

        if (pad.Buttons & PSP_CTRL_LEFT)
            turn = -0.045f;

        if (pad.Buttons & PSP_CTRL_RIGHT)
            turn = 0.045f;

        if (pad.Lx < 100)
            turn = -0.045f;

        if (pad.Lx > 155)
            turn = 0.045f;

        angle += turn;

        float nx = px + cosf(angle) * move;
        float ny = py + sinf(angle) * move;

        if (!blocked(nx, py)) px = nx;
        if (!blocked(px, ny)) py = ny;

        if ((pad.Buttons & PSP_CTRL_CROSS) && ammo > 0) {
            if (flash == 0) {
                ammo--;
                flash = 3;
            }
        }

        if (pad.Buttons & PSP_CTRL_CIRCLE) {
            if (reloadTime == 0)
                reloadTime = 30;
        }

        if (reloadTime > 0) {
            reloadTime--;
            if (reloadTime == 1)
                ammo = 12;
        }

        render();

        sceDisplaySetFrameBuf(
            screen,
            STRIDE,
            PSP_DISPLAY_PIXEL_FORMAT_565,
            PSP_DISPLAY_SETBUF_NEXTFRAME
        );

        sceDisplayWaitVblankStart();
    }

    sceKernelExitGame();
    return 0;
}
