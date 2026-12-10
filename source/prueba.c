#include <math.h>
#include <stdio.h>
#include "raylib.h"
#include "raymath.h"
#include "ConstruirModelo.h"
#include "MapaGLB.h"

static bool ExportarCamaraInicial(const char *path, Camera3D cam) {
    FILE *f = fopen(path, "w");
    if (!f) {
        TraceLog(LOG_ERROR, "No se pudo guardar la camara en %s", path);
        return false;
    }

    fprintf(f, "# Posicion inicial de camara exportada desde Raylib\n");
    fprintf(f, "# Formato: POS_X POS_Y POS_Z TARGET_X TARGET_Y TARGET_Z FOV\n");
    fprintf(f, "%.4f %.4f %.4f %.4f %.4f %.4f %.2f\n",
            cam.position.x, cam.position.y, cam.position.z,
            cam.target.x, cam.target.y, cam.target.z,
            cam.fovy);

    fclose(f);
    printf("Camara exportada a %s -> Pos: (%.2f, %.2f, %.2f) | Target: (%.2f, %.2f, %.2f) | FOV: %.1f\n",
           path,
           cam.position.x, cam.position.y, cam.position.z,
           cam.target.x, cam.target.y, cam.target.z,
           cam.fovy);
    return true;
}

int main(void) {
    InitWindow(960, 640, "Prueba GLB + Camara Libre y FOV - Raylib");
    SetTargetFPS(60);

    Vector3 cam_pos = { 0.0f, 4.0f, 10.0f };
    float yaw = -90.0f * DEG2RAD; // Mirando hacia -Z
    float pitch = -0.15f;
    float fov = 45.0f;

    Camera3D camera = {
        .position   = cam_pos,
        .target     = (Vector3){ 0.0f, 1.0f, 0.0f },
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

    float aviso_timer = 0.0f;
    bool ultimo_export_ok = false;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (aviso_timer > 0.0f) aviso_timer -= dt;

        // Girar izquierda / derecha con flechas
        float vel_giro = 1.8f;
        if (IsKeyDown(KEY_LEFT))  yaw -= vel_giro * dt;
        if (IsKeyDown(KEY_RIGHT)) yaw += vel_giro * dt;

        Vector3 forward = {
            cosf(pitch) * cosf(yaw),
            sinf(pitch),
            cosf(pitch) * sinf(yaw)
        };
        forward = Vector3Normalize(forward);

        // Avanzar / retroceder con flechas arriba / abajo
        float vel_mov = 6.0f;
        if (IsKeyDown(KEY_UP))   cam_pos = Vector3Add(cam_pos, Vector3Scale(forward, vel_mov * dt));
        if (IsKeyDown(KEY_DOWN)) cam_pos = Vector3Subtract(cam_pos, Vector3Scale(forward, vel_mov * dt));

        // Subir / bajar con Q / E
        if (IsKeyDown(KEY_Q)) cam_pos.y += vel_mov * dt;
        if (IsKeyDown(KEY_E)) cam_pos.y -= vel_mov * dt;

        // Ajustar FOV con - / = o Z / X
        float vel_fov = 35.0f;
        if (IsKeyDown(KEY_MINUS) || IsKeyDown(KEY_Z)) fov -= vel_fov * dt;
        if (IsKeyDown(KEY_EQUAL) || IsKeyDown(KEY_X)) fov += vel_fov * dt;
        if (fov < 15.0f) fov = 15.0f;
        if (fov > 110.0f) fov = 110.0f;

        camera.position = cam_pos;
        camera.target = Vector3Add(cam_pos, forward);
        camera.fovy = fov;

        // Exportar posicion inicial de camara con tecla C
        if (IsKeyPressed(KEY_C)) {
            ultimo_export_ok = ExportarCamaraInicial("assets/camara_inicial.txt", camera);
            aviso_timer = 2.5f;
        }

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

            DrawText(TextFormat("Pos: (%.2f, %.2f, %.2f) | FOV: %.1f",
                     camera.position.x, camera.position.y, camera.position.z, camera.fovy),
                     15, 15, 18, RAYWHITE);
            DrawText("Flechas: Mover/Girar | Q/E: Subir/Bajar | -/= o Z/X: FOV | C: Exportar camara",
                     15, 40, 16, YELLOW);

            if (aviso_timer > 0.0f) {
                DrawText(ultimo_export_ok ? "Camara exportada a assets/camara_inicial.txt" : "Error al exportar camara",
                         15, 65, 18, ultimo_export_ok ? GREEN : RED);
            }
        EndDrawing();
    }

    if (personaje_ok) UnloadGlbMap(&personaje);
    if (mapa_ok) UnloadGlbMap(&mapa);
    CloseWindow();
    return 0;
}
