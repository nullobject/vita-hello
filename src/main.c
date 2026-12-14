#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <stdio.h>
#include <vita2d.h>

#define SCREEN_W 960.0f
#define SCREEN_H 544.0f
#define BOX_SIZE 100.0f
#define STICK_DEADZONE 16
#define MOVE_SPEED 6.0f

static float stick_axis(unsigned char raw) {
    int delta = (int)raw - 128;
    if (delta > -STICK_DEADZONE && delta < STICK_DEADZONE) {
        return 0.0f;
    }
    return (float)delta / 127.0f;
}

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

int main(void) {
    vita2d_init();
    vita2d_set_clear_color(RGBA8(24, 28, 40, 255));

    vita2d_pgf *pgf = vita2d_load_default_pgf();

    SceCtrlData pad;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);

    float box_x = (SCREEN_W - BOX_SIZE) * 0.5f;
    float box_y = (SCREEN_H - BOX_SIZE) * 0.5f;

    SceUInt64 fps_last_time = sceKernelGetProcessTimeWide();
    unsigned int fps_frames = 0;
    float fps = 0.0f;
    char fps_text[32] = "0.0 FPS";

    while (1) {
        sceCtrlPeekBufferPositive(0, &pad, 1);

        if (pad.buttons & SCE_CTRL_START) {
            break;
        }

        float dx = stick_axis(pad.lx) + stick_axis(pad.rx);
        float dy = stick_axis(pad.ly) + stick_axis(pad.ry);
        box_x = clampf(box_x + clampf(dx, -1.0f, 1.0f) * MOVE_SPEED, 0.0f, SCREEN_W - BOX_SIZE);
        box_y = clampf(box_y + clampf(dy, -1.0f, 1.0f) * MOVE_SPEED, 0.0f, SCREEN_H - BOX_SIZE);

        fps_frames++;
        SceUInt64 now = sceKernelGetProcessTimeWide();
        SceUInt64 elapsed = now - fps_last_time;
        if (elapsed >= 500000) {
            fps = (float)fps_frames * 1000000.0f / (float)elapsed;
            snprintf(fps_text, sizeof(fps_text), "%.1f FPS", fps);
            fps_frames = 0;
            fps_last_time = now;
        }

        vita2d_start_drawing();
        vita2d_clear_screen();

        vita2d_draw_rectangle(box_x, box_y, BOX_SIZE, BOX_SIZE, RGBA8(80, 180, 255, 255));

        if (pgf) {
            vita2d_pgf_draw_text(pgf, 40, 80, RGBA8(255, 255, 255, 255), 1.5f, "Hello, PS Vita!");
            vita2d_pgf_draw_text(pgf, 40, 130, RGBA8(180, 200, 220, 255), 1.0f,
                                 "Use the analog sticks to move the box. Press START to exit.");

            int fps_w = vita2d_pgf_text_width(pgf, 1.0f, fps_text);
            vita2d_pgf_draw_text(pgf, (int)SCREEN_W - fps_w - 24, 40,
                                 RGBA8(140, 230, 160, 255), 1.0f, fps_text);
        }

        vita2d_end_drawing();
        vita2d_swap_buffers();
    }

    vita2d_wait_rendering_done();
    if (pgf) {
        vita2d_free_pgf(pgf);
    }
    vita2d_fini();

    sceKernelExitProcess(0);
    return 0;
}
