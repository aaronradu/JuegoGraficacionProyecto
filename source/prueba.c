#include <math.h>
#include "raylib.h"
#include "raymath.h"
#include "ConstruirModelo.h"
#include "MapaGLB.h"

int main(void) {
    InitWindow(960, 640, "Escenario GLB + Personaje GLB desde TXT - Raylib");
    SetTargetFPS(60);

    Camera3D camera = {
        .position   = (Vector3){ 0.0f, 4.0f, 10.0f },
        .target     = (Vector3){ 0.0f, 1.0f, 0.0f },
        .up         = (Vector3){ 0.0f, 1.0f, 0.0f },
        .fovy       = 45.0f,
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

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        if (IsKeyDown(KEY_W)) camera.position = Vector3Add(camera.position, Vector3Scale(forward, 5.0f * dt));
        if (IsKeyDown(KEY_S)) camera.position = Vector3Subtract(camera.position, Vector3Scale(forward, 5.0f * dt));

        BeginDrawing();
            ClearBackground((Color){ 30, 35, 45, 255 });

            BeginMode3D(camera);
                DrawGrid(20, 1.0f);

                if (mapa_ok) {
                    DrawGlbMap(&mapa, WHITE);
                }
                if (personaje_ok) {
                    DrawGlbMap(&personaje, WHITE);
                }
            EndMode3D();

            DrawText(TextFormat("MAPA: %s (%s)",
                     mapa_ok ? "OK" : "NO",
                     cfg_mapa_ok ? cfg_mapa.filepath : "sin configurar"), 15, 15, 18, RAYWHITE);
            DrawText(TextFormat("PERSONAJE: %s (%s)",
                     personaje_ok ? "OK" : "NO",
                     cfg_pers_ok ? cfg_personaje.filepath : "sin configurar"), 15, 40, 18, YELLOW);
        EndDrawing();
    }

    if (personaje_ok) UnloadGlbMap(&personaje);
    if (mapa_ok) UnloadGlbMap(&mapa);
    CloseWindow();
    return 0;
}
