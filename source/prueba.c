#include "raylib.h"
#include "ConstruirModelo.h"

int main(void) {
    InitWindow(900, 600, "Prueba ConstruirModelo");
    SetTargetFPS(60);

    Camera3D camera = {
        .position = (Vector3){ 0.0f, 1.5f, 6.0f },
        .target   = (Vector3){ 0.0f, 1.0f, 0.0f },
        .up       = (Vector3){ 0.0f, 1.0f, 0.0f },
        .fovy     = 45.0f,
        .projection = CAMERA_PERSPECTIVE
    };

    AnimatedFaceModel modelo = { 0 };
    // Cambia las rutas según tus archivos reales dentro de assets/
    bool cargado = LoadAnimatedFaceModel(&modelo, "assets/rostro.txt", "assets/textura.png");

    int extra_shapes = modelo.num_shapes > 1 ? modelo.num_shapes - 1 : 0;
    float pesos[8] = { 0 };

    while (!WindowShouldClose()) {
        if (cargado && extra_shapes > 0) {
            float dt = GetFrameTime();
            if (IsKeyDown(KEY_ONE)) pesos[0] += dt * 1.5f;
            if (IsKeyDown(KEY_Q))   pesos[0] -= dt * 1.5f;
            if (pesos[0] < 0.0f) pesos[0] = 0.0f;
            if (pesos[0] > 1.0f) pesos[0] = 1.0f;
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

            if (!cargado) {
                DrawText("Revisa las rutas de tu modelo/textura en assets/", 20, 20, 20, RED);
            }
        EndDrawing();
    }

    if (cargado) {
        UnloadAnimatedFaceModel(&modelo);
    }
    CloseWindow();
    return 0;
}
