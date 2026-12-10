#include <math.h>
#include "raylib.h"
#include "raymath.h"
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
    bool cargado = LoadAnimatedFaceModel(&modelo, "assets/rostro.txt", "assets/chess.png");

    int extra_shapes = modelo.num_shapes > 1 ? modelo.num_shapes - 1 : 0;
    float pesos[16] = { 0 };

    bool modo_xzy = false;
    bool wireframe = false;
    float rot_x = 0.0f;
    float rot_y = 0.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        if (IsKeyPressed(KEY_T)) modo_xzy = !modo_xzy;
        if (IsKeyPressed(KEY_M)) wireframe = !wireframe;

        if (IsKeyDown(KEY_RIGHT)) rot_y += 90.0f * dt;
        if (IsKeyDown(KEY_LEFT))  rot_y -= 90.0f * dt;
        if (IsKeyDown(KEY_UP))    rot_x -= 90.0f * dt;
        if (IsKeyDown(KEY_DOWN))  rot_x += 90.0f * dt;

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
                rot_x = 0.0f;
                rot_y = 0.0f;
                modo_xzy = false;
            }

            ApplyShapeWeights(&modelo, pesos);
        }

        BeginDrawing();
            ClearBackground((Color){ 25, 25, 35, 255 });

            BeginMode3D(camera);
                DrawGrid(10, 1.0f);

                if (cargado) {
                    Matrix rot = MatrixMultiply(
                        MatrixRotateX(DEG2RAD * rot_x),
                        MatrixRotateY(DEG2RAD * rot_y)
                    );

                    if (modo_xzy) {
                        // Intercambia Y y Z (XZY)
                        Matrix swap_yz = MatrixMultiply(
                            MatrixRotateX(DEG2RAD * 90.0f),
                            MatrixScale(1.0f, 1.0f, -1.0f)
                        );
                        modelo.model.transform = MatrixMultiply(swap_yz, rot);
                    } else {
                        modelo.model.transform = rot;
                    }

                    if (wireframe) {
                        DrawModelWires(modelo.model, (Vector3){ 0.0f, 0.0f, 0.0f }, 1.0f, GREEN);
                    } else {
                        DrawAnimatedFaceModel(&modelo, (Vector3){ 0.0f, 0.0f, 0.0f }, 1.0f, WHITE);
                    }

                    modelo.model.transform = MatrixIdentity();
                }
            EndMode3D();

            if (cargado) {
                DrawText("1/Q: Shape 1 | 2/W: Shape 2 | Flechas: Rotar | R: Reset", 15, 15, 18, RAYWHITE);
                DrawText(TextFormat("T: Ejes [%s] | M: Wireframe [%s]",
                         modo_xzy ? "XZY" : "XYZ",
                         wireframe ? "ON" : "OFF"), 15, 42, 18, YELLOW);
            } else {
                DrawText("Error al cargar assets/rostro.txt o assets/chess.png", 15, 15, 20, RED);
            }
        EndDrawing();
    }

    if (cargado) {
        UnloadAnimatedFaceModel(&modelo);
    }
    CloseWindow();
    return 0;
}
