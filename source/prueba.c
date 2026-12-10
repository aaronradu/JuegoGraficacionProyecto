#include <math.h>
#include "raylib.h"
#include "ConstruirModelo.h"

int main(void) {
    InitWindow(960, 640, "Prueba Modelo Animado - Raylib");
    SetTargetFPS(60);

    Camera3D camera = {
        .position   = (Vector3){ 0.0f, 1.5f, 6.0f },
        .target     = (Vector3){ 0.0f, 1.0f, 0.0f },
        .up         = (Vector3){ 0.0f, 1.0f, 0.0f },
        .fovy       = 45.0f,
        .projection = CAMERA_PERSPECTIVE
    };

    AnimatedFaceModel modelo = { 0 };
    // Ajusta estas rutas según los archivos que pongas dentro de assets/
    bool cargado = LoadAnimatedFaceModel(&modelo, "assets/rostro.txt", "assets/textura.png");

    int extra_shapes = modelo.num_shapes > 1 ? modelo.num_shapes - 1 : 0;
    float pesos[16] = { 0 };

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        if (cargado && extra_shapes > 0) {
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
                if (cargado) {
                    DrawAnimatedFaceModel(&modelo, (Vector3){ 0.0f, 0.0f, 0.0f }, 1.0f, WHITE);
                }
            EndMode3D();

            if (cargado) {
                DrawText("1/Q: Shape 1 | 2/W: Shape 2 | R: Reset", 15, 15, 20, RAYWHITE);
            } else {
                DrawText("Error al cargar assets/rostro.txt o assets/textura.png", 15, 15, 20, RED);
            }
        EndDrawing();
    }

    if (cargado) {
        UnloadAnimatedFaceModel(&modelo);
    }
    CloseWindow();
    return 0;
}
