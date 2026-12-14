#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vita2d.h>

int main(void) {
    vita2d_init();
    vita2d_set_clear_color(RGBA8(24, 28, 40, 255));

    vita2d_pgf *pgf = vita2d_load_default_pgf();

    SceCtrlData pad;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);

    float box_x = 430.0f;
    float box_y = 260.0f;

    while (1) {
        sceCtrlPeekBufferPositive(0, &pad, 1);

        if (pad.buttons & SCE_CTRL_START) {
            break;
        }
        if (pad.buttons & SCE_CTRL_LEFT)  box_x -= 4.0f;
        if (pad.buttons & SCE_CTRL_RIGHT) box_x += 4.0f;
        if (pad.buttons & SCE_CTRL_UP)    box_y -= 4.0f;
        if (pad.buttons & SCE_CTRL_DOWN)  box_y += 4.0f;

        vita2d_start_drawing();
        vita2d_clear_screen();

        vita2d_draw_rectangle(box_x, box_y, 100.0f, 100.0f, RGBA8(80, 180, 255, 255));

        if (pgf) {
            vita2d_pgf_draw_text(pgf, 40, 80, RGBA8(255, 255, 255, 255), 1.5f, "Hello, PS Vita!");
            vita2d_pgf_draw_text(pgf, 40, 130, RGBA8(180, 200, 220, 255), 1.0f,
                                 "Use D-Pad to move the box. Press START to exit.");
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
