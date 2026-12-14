#include <math.h>
#include <psp2/ctrl.h>
#include <psp2/gxm.h>
#include <psp2/kernel/processmgr.h>
#include <stdio.h>
#include <vita2d.h>

#define SCREEN_W       960.0f
#define SCREEN_H       544.0f
#define STICK_DEADZONE 32.0f
#define NEAR_CLIP      0.2f
#define FOV_SCALE      520.0f

typedef struct {
    float x, y, z;
} Vec3;

typedef struct {
    int idx[4];
    unsigned char r, g, b;
} Face;

static const Vec3 CUBE_VERTS[8] = {
    { -1.0f, -1.0f, -1.0f }, // 0
    {  1.0f, -1.0f, -1.0f }, // 1
    {  1.0f,  1.0f, -1.0f }, // 2
    { -1.0f,  1.0f, -1.0f }, // 3
    { -1.0f, -1.0f,  1.0f }, // 4
    {  1.0f, -1.0f,  1.0f }, // 5
    {  1.0f,  1.0f,  1.0f }, // 6
    { -1.0f,  1.0f,  1.0f }, // 7
};

// Outward-facing CCW quads (in right-handed coords: +X right, +Y up, +Z out of screen)
static const Face CUBE_FACES[6] = {
    { { 4, 5, 6, 7 },  90, 185, 255 }, // Front  (+Z)
    { { 1, 0, 3, 2 }, 255, 115, 115 }, // Back   (-Z)
    { { 0, 4, 7, 3 }, 120, 230, 150 }, // Left   (-X)
    { { 5, 1, 2, 6 }, 255, 200,  95 }, // Right  (+X)
    { { 7, 6, 2, 3 }, 195, 145, 255 }, // Top    (+Y)
    { { 0, 1, 5, 4 }, 255, 145, 210 }, // Bottom (-Y)
};

static Vec3 vec3_sub(Vec3 a, Vec3 b) {
    return (Vec3){ a.x - b.x, a.y - b.y, a.z - b.z };
}

static Vec3 vec3_cross(Vec3 a, Vec3 b) {
    return (Vec3){
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

static float vec3_dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static Vec3 vec3_normalize(Vec3 v) {
    float len = sqrtf(vec3_dot(v, v));
    if (len < 1e-6f) {
        return (Vec3){ 0.0f, 0.0f, 1.0f };
    }
    float inv = 1.0f / len;
    return (Vec3){ v.x * inv, v.y * inv, v.z * inv };
}

static Vec3 rotate_point(Vec3 p, float yaw, float pitch) {
    float cy = cosf(yaw), sy = sinf(yaw);
    float cp = cosf(pitch), sp = sinf(pitch);

    // Yaw around Y
    Vec3 r1 = {
        p.x * cy + p.z * sy,
        p.y,
        -p.x * sy + p.z * cy
    };

    // Pitch around X
    return (Vec3){
        r1.x,
        r1.y * cp - r1.z * sp,
        r1.y * sp + r1.z * cp
    };
}

// Convert right-handed camera-space point (camera looks down -Z, object at z_cam = p.z - cam_dist)
// into screen coordinates, returning 1 if in front of the near clip plane.
static int project_point(Vec3 cam, float *sx, float *sy) {
    float depth = -cam.z;
    if (depth < NEAR_CLIP) {
        return 0;
    }
    *sx = SCREEN_W * 0.5f + (cam.x / depth) * FOV_SCALE;
    *sy = SCREEN_H * 0.5f - (cam.y / depth) * FOV_SCALE;
    return 1;
}

static void draw_clipped_line_3d(Vec3 a, Vec3 b, unsigned int color) {
    // Camera looks down -Z, so visible region is z <= -NEAR_CLIP
    float za = -a.z;
    float zb = -b.z;
    if (za < NEAR_CLIP && zb < NEAR_CLIP) {
        return;
    }
    if (za < NEAR_CLIP) {
        float t = (NEAR_CLIP - za) / (zb - za);
        a.x += (b.x - a.x) * t;
        a.y += (b.y - a.y) * t;
        a.z += (b.z - a.z) * t;
    } else if (zb < NEAR_CLIP) {
        float t = (NEAR_CLIP - zb) / (za - zb);
        b.x += (a.x - b.x) * t;
        b.y += (a.y - b.y) * t;
        b.z += (a.z - b.z) * t;
    }

    float x0, y0, x1, y1;
    if (project_point(a, &x0, &y0) && project_point(b, &x1, &y1)) {
        vita2d_draw_line(x0, y0, x1, y1, color);
    }
}

static void read_stick(unsigned char raw_x, unsigned char raw_y, float *out_x, float *out_y) {
    float dx = (float)raw_x - 128.0f;
    float dy = (float)raw_y - 128.0f;
    float mag = sqrtf(dx * dx + dy * dy);
    if (mag <= STICK_DEADZONE) {
        *out_x = 0.0f;
        *out_y = 0.0f;
        return;
    }
    float scaled = (mag - STICK_DEADZONE) / (127.0f - STICK_DEADZONE);
    if (scaled > 1.0f) {
        scaled = 1.0f;
    }
    *out_x = (dx / mag) * scaled;
    *out_y = (dy / mag) * scaled;
}

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

int main(void) {
    vita2d_init();
    vita2d_set_clear_color(RGBA8(18, 22, 32, 255));

    vita2d_pgf *pgf = vita2d_load_default_pgf();

    SceCtrlData pad = {0};
    unsigned int prev_buttons = 0;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);

    float yaw = 0.65f;
    float pitch = 0.45f;
    float cam_dist = 5.0f;
    int auto_spin = 0;

    Vec3 light_dir = vec3_normalize((Vec3){ 0.45f, 0.75f, 0.85f });

    SceUInt64 prev_time = sceKernelGetProcessTimeWide();
    SceUInt64 fps_last_time = prev_time;
    unsigned int fps_frames = 0;
    float fps = 0.0f;
    char fps_text[32] = "0.0 FPS";

    while (1) {
        SceUInt64 now = sceKernelGetProcessTimeWide();
        float dt = (float)(now - prev_time) / 1000000.0f;
        if (dt > 0.1f) dt = 0.1f;
        prev_time = now;

        if (sceCtrlPeekBufferPositive(0, &pad, 1) >= 0) {
            unsigned int pressed = pad.buttons & ~prev_buttons;
            prev_buttons = pad.buttons;

            if (pressed & SCE_CTRL_START) {
                break;
            }
            if (pressed & SCE_CTRL_CROSS) {
                auto_spin = !auto_spin;
            }
            if (pressed & SCE_CTRL_SQUARE) {
                yaw = 0.65f;
                pitch = 0.45f;
                cam_dist = 5.0f;
                auto_spin = 0;
            }

            float lx, ly, rx, ry;
            read_stick(pad.lx, pad.ly, &lx, &ly);
            read_stick(pad.rx, pad.ry, &rx, &ry);

            yaw += lx * 2.4f * dt;
            pitch = clampf(pitch + ly * 2.4f * dt, -1.45f, 1.45f);
            cam_dist = clampf(cam_dist + ry * 4.5f * dt, 2.4f, 12.0f);
        }

        if (auto_spin) {
            yaw += 0.9f * dt;
        }

        fps_frames++;
        SceUInt64 elapsed = now - fps_last_time;
        if (elapsed >= 500000) {
            fps = (float)fps_frames * 1000000.0f / (float)elapsed;
            snprintf(fps_text, sizeof(fps_text), "%.1f FPS", fps);
            fps_frames = 0;
            fps_last_time = now;
        }

        vita2d_start_drawing();
        vita2d_clear_screen();

        // Draw subtle 3D floor grid beneath the cube (y = -1.6)
        const int grid_half = 5;
        const float grid_y = -1.6f;
        unsigned int grid_col = RGBA8(42, 52, 72, 255);
        unsigned int axis_col = RGBA8(68, 86, 120, 255);
        for (int i = -grid_half; i <= grid_half; i++) {
            float f = (float)i;
            unsigned int col = (i == 0) ? axis_col : grid_col;

            Vec3 a = rotate_point((Vec3){ f, grid_y, -(float)grid_half }, yaw, pitch);
            Vec3 b = rotate_point((Vec3){ f, grid_y,  (float)grid_half }, yaw, pitch);
            a.z -= cam_dist;
            b.z -= cam_dist;
            draw_clipped_line_3d(a, b, col);

            Vec3 c = rotate_point((Vec3){ -(float)grid_half, grid_y, f }, yaw, pitch);
            Vec3 d = rotate_point((Vec3){  (float)grid_half, grid_y, f }, yaw, pitch);
            c.z -= cam_dist;
            d.z -= cam_dist;
            draw_clipped_line_3d(c, d, col);
        }

        // Transform cube vertices into camera space
        Vec3 cam_verts[8];
        float proj_x[8], proj_y[8];
        int proj_ok[8];
        for (int i = 0; i < 8; i++) {
            cam_verts[i] = rotate_point(CUBE_VERTS[i], yaw, pitch);
            cam_verts[i].z -= cam_dist;
            proj_ok[i] = project_point(cam_verts[i], &proj_x[i], &proj_y[i]);
        }

        // Build visible cube triangles in GPU-mapped temp pool
        vita2d_color_vertex *tri_verts = (vita2d_color_vertex *)vita2d_pool_memalign(
            6 * 6 * sizeof(vita2d_color_vertex), sizeof(vita2d_color_vertex));
        size_t vert_count = 0;

        int visible_faces[6];
        int visible_count = 0;

        for (int f = 0; f < 6; f++) {
            int i0 = CUBE_FACES[f].idx[0];
            int i1 = CUBE_FACES[f].idx[1];
            int i2 = CUBE_FACES[f].idx[2];
            int i3 = CUBE_FACES[f].idx[3];
            if (!proj_ok[i0] || !proj_ok[i1] || !proj_ok[i2] || !proj_ok[i3]) {
                continue;
            }

            Vec3 v0 = cam_verts[i0];
            Vec3 v1 = cam_verts[i1];
            Vec3 v2 = cam_verts[i2];
            Vec3 normal = vec3_normalize(vec3_cross(vec3_sub(v1, v0), vec3_sub(v2, v0)));

            // Back-face cull in camera space (camera sits at origin)
            if (vec3_dot(normal, v0) >= 0.0f) {
                continue;
            }

            // Directional Lambertian shading
            float diff = vec3_dot(normal, light_dir);
            if (diff < 0.0f) diff = 0.0f;
            float shade = 0.30f + 0.70f * diff;

            unsigned int cr = (unsigned int)((float)CUBE_FACES[f].r * shade);
            unsigned int cg = (unsigned int)((float)CUBE_FACES[f].g * shade);
            unsigned int cb = (unsigned int)((float)CUBE_FACES[f].b * shade);
            unsigned int color = RGBA8(cr, cg, cb, 255);

            if (tri_verts) {
                int quad_tris[6] = { i0, i1, i2, i0, i2, i3 };
                for (int k = 0; k < 6; k++) {
                    int vi = quad_tris[k];
                    tri_verts[vert_count].x = proj_x[vi];
                    tri_verts[vert_count].y = proj_y[vi];
                    tri_verts[vert_count].z = 0.5f;
                    tri_verts[vert_count].color = color;
                    vert_count++;
                }
            }
            visible_faces[visible_count++] = f;
        }

        if (tri_verts && vert_count > 0) {
            vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLES, tri_verts, vert_count);
        }

        // Crisp edges around visible faces
        unsigned int edge_col = RGBA8(16, 20, 30, 220);
        for (int n = 0; n < visible_count; n++) {
            const Face *face = &CUBE_FACES[visible_faces[n]];
            for (int e = 0; e < 4; e++) {
                int a = face->idx[e];
                int b = face->idx[(e + 1) & 3];
                vita2d_draw_line(proj_x[a], proj_y[a], proj_x[b], proj_y[b], edge_col);
            }
        }

        // HUD
        if (pgf) {
            vita2d_pgf_draw_text(pgf, 24, 38, RGBA8(255, 255, 255, 255), 1.2f, "3D Cube");
            vita2d_pgf_draw_textf(pgf, 24, 66, RGBA8(170, 190, 215, 255), 0.9f,
                                  "Yaw: %.2f   Pitch: %.2f   Zoom: %.2f%s",
                                  yaw, pitch, cam_dist, auto_spin ? "   [Auto-spin]" : "");

            int fps_w = vita2d_pgf_text_width(pgf, 1.0f, fps_text);
            vita2d_pgf_draw_text(pgf, (int)SCREEN_W - fps_w - 24, 38,
                                 RGBA8(140, 230, 160, 255), 1.0f, fps_text);

            vita2d_pgf_draw_text(pgf, 24, (int)SCREEN_H - 20, RGBA8(160, 175, 200, 255), 0.85f,
                                 "L-Stick: Rotate   |   R-Stick Y: Zoom   |   X: Auto-spin   |   Square: Reset   |   START: Exit");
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
