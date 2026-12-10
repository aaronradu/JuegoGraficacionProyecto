#include <math.h>
#include "raylib.h"
#include "raymath.h"
#include "ConstruirModelo.h"
#include "MapaGLB.h"

int main(void) {
    InitWindow(960, 640, "Mapa GLB + Modelo Animado - Raylib");
    SetTargetFPS(60);

    Camera3D camera = {
        .position   = (Vector3){ 0.0f, 2.0f, 7.0f },
        .target     = (Vector3){ 0.0f, 1.0f, 0.0f },
        .up         = (Vector3){ 0.0f, 1.0f, 0.0f },
        .fovy       = 45.0f,
        .projection = CAMERA_PERSPECTIVE
    };

    ScenePlacement pos_mapa = { .position = { 0.0f, 0.0f, 0.0f }, .scale = 1.0f };
    ScenePlacement pos_fondo = { .position = { 0.0f, 0.0f, 0.0f }, .scale = 1.0f };

    LoadScenePlacementByName("assets/posiciones.txt", "MAPA", &pos_mapa);
    LoadScenePlacementByName("assets/posiciones.txt", "PERSONAJE_FONDO", &pos_fondo);

    GlbMapScene mapa = { 0 };
    bool mapa_cargado = LoadGlbMap(&mapa, "assets/mapa.glb", pos_mapa.position, pos_mapa.scale);

    AnimatedFaceModel modelo = { 0 };
    bool modelo_cargado = LoadAnimatedFaceModel(&modelo, "assets/rostro.txt", "assets/chess.png");

    int extra_shapes = modelo.num_shapes > 1 ? modelo.num_shapes - 1 : 0;
    float pesos[16] = { 0 };

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        if (modelo_cargado && extra_shapes > 0) {
            if (IsKeyDown(KEY_ONE)) pesos[0] += dt * 1.5f;
            if (IsKeyDown(KEY_Q))   pesos[0] -= dt * 1.5f;
            if (pesos[0] < 0.0f) pesos[0] = 0.0f;
            if (pesos[0] > 1.0f) pesos[0] = 1.0f;

            if (extra_shapes >= 2) {
                if (IsKeyDown(KEY_TWO)) pesos[1] += dt * 1.5f;
                if (IsKeyDown(KEY_W))   pesos[1] -= dt * 1.5f;
                if (pesos[1] < 0.0f) pesos[1] = 0.0f;
                if (pesos[1] > 1.0f) pesos[1] = 1.0f;
            }

            if (IsKeyPressed(KEY_R)) {
                for (int i = 0; i < extra_shapes && i < 16; i++) pesos[i] = 0.0f;
            }

            ApplyShapeWeights(&modelo, pesos);
        }

        BeginDrawing();
            ClearBackground((Color){ 25, 25, 35, 255 });

            BeginMode3D(camera);
                DrawGrid(10, 1.0f);

                if (mapa_cargado) {
                    DrawGlbMap(&mapa, WHITE);
                }

                if (modelo_cargado) {
                    DrawAnimatedFaceModel(&modelo, pos_fondo.position, pos_fondo.scale, WHITE);
                }
            EndMode3D();

            DrawText(TextFormat("Mapa GLB: %s | Modelo: %s",
                     mapa_cargado ? "OK" : "NO",
                     modelo_cargado ? "OK" : "NO"), 15, 15, 18, RAYWHITE);
            DrawText("Edita assets/posiciones.txt para cambiar posiciones iniciales", 15, 40, 16, YELLOW);
        EndDrawing();
    }

    if (modelo_cargado) UnloadAnimatedFaceModel(&modelo);
    if (mapa_cargado) UnloadGlbMap(&mapa);
    CloseWindow();
    return 0;
}
