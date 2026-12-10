#include <math.h>
#include <stdio.h>
#include <string.h>
#include "raylib.h"
#include "raymath.h"
#include "ConstruirModelo.h"
#include "MapaGLB.h"

static bool CargarCamaraGuardada(const char *path, Vector3 *out_pos, Vector3 *out_target, float *out_fov) {
    FILE *f = fopen(path, "r");
    if (!f) return false;

    char line[512];
    while (fgets(line, sizeof(line), f) != NULL) {
        char *p = line;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p == '\0' || *p == '#') continue;

        float px, py, pz, tx, ty, tz, fov;
        if (sscanf(p, "%f %f %f %f %f %f %f", &px, &py, &pz, &tx, &ty, &tz, &fov) == 7) {
            *out_pos = (Vector3){ px, py, pz };
            *out_target = (Vector3){ tx, ty, tz };
            if (fov >= 15.0f && fov <= 110.0f) {
                *out_fov = fov;
            }
            fclose(f);
            return true;
        }
    }

    fclose(f);
    return false;
}

static bool CargarAreaGuardada(const char *path, float *cx, float *cz, float *half_x, float *half_z) {
    FILE *f = fopen(path, "r");
    if (!f) return false;

    char line[512];
    while (fgets(line, sizeof(line), f) != NULL) {
        char *p = line;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p == '\0' || *p == '#') continue;

        float min_x, max_x, min_z, max_z;
        if (sscanf(p, "%f %f %f %f", &min_x, &max_x, &min_z, &max_z) == 4) {
            *cx = 0.5f * (min_x + max_x);
            *cz = 0.5f * (min_z + max_z);
            *half_x = 0.5f * fabsf(max_x - min_x);
            *half_z = 0.5f * fabsf(max_z - min_z);
            if (*half_x < 0.5f) *half_x = 0.5f;
            if (*half_z < 0.5f) *half_z = 0.5f;
            fclose(f);
            return true;
        }
    }

    fclose(f);
    return false;
}

static bool ExportarAreaJuego(const char *path, float min_x, float max_x, float min_z, float max_z) {
    FILE *f = fopen(path, "w");
    if (!f) {
        TraceLog(LOG_ERROR, "No se pudo guardar el area en %s", path);
        return false;
    }

    fprintf(f, "# Area de juego exportada desde prueba2\n");
    fprintf(f, "# Formato: MIN_X MAX_X MIN_Z MAX_Z\n");
    fprintf(f, "%.4f %.4f %.4f %.4f\n", min_x, max_x, min_z, max_z);
    fclose(f);

    printf("Area exportada a %s -> X:[%.2f, %.2f] Z:[%.2f, %.2f]\n",
           path, min_x, max_x, min_z, max_z);
    return true;
}

static void DibujarLimitesArea(float cx, float cz, float min_x, float max_x, float min_z, float max_z,
                                float y_base, float altura, Color color) {
    Vector3 c00 = { min_x, y_base, min_z };
    Vector3 c10 = { max_x, y_base, min_z };
    Vector3 c11 = { max_x, y_base, max_z };
    Vector3 c01 = { min_x, y_base, max_z };

    DrawLine3D(c00, c10, color);
    DrawLine3D(c10, c11, color);
    DrawLine3D(c11, c01, color);
    DrawLine3D(c01, c00, color);

    // Marcador central para apreciar claramente la traslacion
    DrawLine3D((Vector3){ cx - 0.5f, y_base + 0.02f, cz },
               (Vector3){ cx + 0.5f, y_base + 0.02f, cz }, color);
    DrawLine3D((Vector3){ cx, y_base + 0.02f, cz - 0.5f },
               (Vector3){ cx, y_base + 0.02f, cz + 0.5f }, color);

    if (altura > 0.0f) {
        Vector3 t00 = { min_x, y_base + altura, min_z };
        Vector3 t10 = { max_x, y_base + altura, min_z };
        Vector3 t11 = { max_x, y_base + altura, max_z };
        Vector3 t01 = { min_x, y_base + altura, max_z };

        DrawLine3D(c00, t00, color);
        DrawLine3D(c10, t10, color);
        DrawLine3D(c11, t11, color);
        DrawLine3D(c01, t01, color);

        DrawLine3D(t00, t10, color);
        DrawLine3D(t10, t11, color);
        DrawLine3D(t11, t01, color);
        DrawLine3D(t01, t00, color);
    }
}

int main(void) {
    InitWindow(960, 640, "Prueba 2 - Trasladar y Escalar Area - Raylib");
    SetTargetFPS(60);

    Vector3 cam_pos = { 0.0f, 5.0f, 11.0f };
    Vector3 cam_target = { 0.0f, 1.0f, 0.0f };
    float fov = 45.0f;
    CargarCamaraGuardada("assets/camara_inicial.txt", &cam_pos, &cam_target, &fov);

    Camera3D camera = {
        .position   = cam_pos,
        .target     = cam_target,
        .up         = (Vector3){ 0.0f, 1.0f, 0.0f },
        .fovy       = fov,
        .projection = CAMERA_PERSPECTIVE
    };

    GlbMapConfig cfg_mapa = { 0 };
    GlbMapConfig cfg_personaje = { 0 };
    GlbMapScene mapa = { 0 };
    GlbMapScene personaje = { 0 };

    bool cfg_mapa_ok = LoadGlbConfigByKey("assets/mapa_actual.txt", "assets", "MAPA", &cfg_mapa);
    bool mapa_ok = cfg_mapa_ok && LoadGlbMap(&mapa, cfg_mapa.filepath, cfg_mapa.position, cfg_mapa.scale);

    bool cfg_pers_ok = LoadGlbConfigByKey("assets/mapa_actual.txt", "assets", "PERSONAJE", &cfg_personaje);
    bool personaje_ok = cfg_pers_ok && LoadGlbMap(&personaje, cfg_personaje.filepath, cfg_personaje.position, cfg_personaje.scale);

    float area_cx = 0.0f;
    float area_cz = 0.0f;
    float area_half_x = 5.0f;
    float area_half_z = 5.0f;
    CargarAreaGuardada("assets/area_juego.txt", &area_cx, &area_cz, &area_half_x, &area_half_z);

    bool modo_escalar_area = false; // false = TRASLADAR, true = ESCALAR

    Vector3 pj_pos = personaje_ok ? personaje.position : (Vector3){ 0.0f, 0.0f, 0.0f };
    float pj_base_y = pj_pos.y;
    float pj_vel_y = 0.0f;
    bool en_suelo = true;
    float pj_rot_y = 0.0f;

    bool toco_borde = false;
    float aviso_timer = 0.0f;
    bool ultimo_export_ok = false;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (aviso_timer > 0.0f) aviso_timer -= dt;
        toco_borde = false;

        if (IsKeyPressed(KEY_TAB)) {
            modo_escalar_area = !modo_escalar_area;
        }

        float vel_area_mover = 6.0f;
        float vel_area_escala = 6.0f;

        if (!modo_escalar_area) {
            // TRASLADAR centro del area con flechas
            if (IsKeyDown(KEY_LEFT))  area_cx -= vel_area_mover * dt;
            if (IsKeyDown(KEY_RIGHT)) area_cx += vel_area_mover * dt;
            if (IsKeyDown(KEY_UP))    area_cz -= vel_area_mover * dt;
            if (IsKeyDown(KEY_DOWN))  area_cz += vel_area_mover * dt;
        } else {
            // ESCALAR ancho (X) y largo (Z) del area con flechas
            if (IsKeyDown(KEY_LEFT))  area_half_x -= vel_area_escala * dt;
            if (IsKeyDown(KEY_RIGHT)) area_half_x += vel_area_escala * dt;
            if (IsKeyDown(KEY_DOWN))  area_half_z -= vel_area_escala * dt;
            if (IsKeyDown(KEY_UP))    area_half_z += vel_area_escala * dt;

            if (area_half_x < 0.5f) area_half_x = 0.5f;
            if (area_half_z < 0.5f) area_half_z = 0.5f;
        }

        float area_min_x = area_cx - area_half_x;
        float area_max_x = area_cx + area_half_x;
        float area_min_z = area_cz - area_half_z;
        float area_max_z = area_cz + area_half_z;

        if (IsKeyPressed(KEY_G)) {
            ultimo_export_ok = ExportarAreaJuego("assets/area_juego.txt", area_min_x, area_max_x, area_min_z, area_max_z);
            aviso_timer = 2.5f;
        }

        float vel_mov = 5.0f;
        if (IsKeyDown(KEY_D)) {
            pj_pos.z -= vel_mov * dt;
            pj_rot_y = 0.0f;
        }
        if (IsKeyDown(KEY_A)) {
            pj_pos.z += vel_mov * dt;
            pj_rot_y = 180.0f;
        }
        if (IsKeyDown(KEY_W)) {
            pj_pos.x -= vel_mov * dt;
        }
        if (IsKeyDown(KEY_S)) {
            pj_pos.x += vel_mov * dt;
        }

        if (IsKeyPressed(KEY_SPACE) && en_suelo) {
            pj_vel_y = 7.5f;
            en_suelo = false;
        }

        float gravedad = -18.0f;
        pj_vel_y += gravedad * dt;
        pj_pos.y += pj_vel_y * dt;
        if (pj_pos.y <= pj_base_y) {
            pj_pos.y = pj_base_y;
            pj_vel_y = 0.0f;
            en_suelo = true;
        }

        if (pj_pos.x < area_min_x) { pj_pos.x = area_min_x; toco_borde = true; }
        if (pj_pos.x > area_max_x) { pj_pos.x = area_max_x; toco_borde = true; }
        if (pj_pos.z < area_min_z) { pj_pos.z = area_min_z; toco_borde = true; }
        if (pj_pos.z > area_max_z) { pj_pos.z = area_max_z; toco_borde = true; }

        BeginDrawing();
            ClearBackground((Color){ 28, 34, 44, 255 });

            BeginMode3D(camera);
                DrawGrid(20, 1.0f);

                if (mapa_ok) {
                    DrawGlbMap(&mapa, WHITE);
                }

                DibujarLimitesArea(area_cx, area_cz, area_min_x, area_max_x, area_min_z, area_max_z,
                                   pj_base_y, 1.5f,
                                   toco_borde ? RED : (modo_escalar_area ? SKYBLUE : YELLOW));

                if (personaje_ok) {
                    personaje.model.transform = MatrixRotateY(DEG2RAD * pj_rot_y);
                    DrawModel(personaje.model, pj_pos, personaje.scale, WHITE);
                    personaje.model.transform = MatrixIdentity();
                } else {
                    DrawCube(pj_pos, 0.8f, 0.8f, 0.8f, ORANGE);
                }
            EndMode3D();

            DrawText(TextFormat("Modo Area: [%s] (TAB) | Centro: (%.2f, %.2f) | X:[%.2f, %.2f] Z:[%.2f, %.2f]",
                     modo_escalar_area ? "ESCALAR" : "TRASLADAR",
                     area_cx, area_cz, area_min_x, area_max_x, area_min_z, area_max_z),
                     15, 15, 17, RAYWHITE);
            DrawText("Flechas: Trasladar/Escalar area | WASD: Mover PJ | ESPACIO: Saltar | G: Exportar area_juego.txt",
                     15, 40, 16, YELLOW);

            if (toco_borde) {
                DrawText("Limite de area alcanzado", 15, 65, 18, RED);
            }
            if (aviso_timer > 0.0f) {
                DrawText(ultimo_export_ok ? "Area guardada en assets/area_juego.txt" : "Error al guardar area",
                         15, 90, 18, ultimo_export_ok ? GREEN : RED);
            }
        EndDrawing();
    }

    if (personaje_ok) UnloadGlbMap(&personaje);
    if (mapa_ok) UnloadGlbMap(&mapa);
    CloseWindow();
    return 0;
}
