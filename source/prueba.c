#include <math.h>
#include <stdio.h>
#include <string.h>
#include "raylib.h"
#include "raymath.h"
#include "ConstruirModelo.h"
#include "ConfigJuego.h"
#include "MapaGLB.h"

int main(void) {
    InitWindow(960, 640, "Prueba GLB + Modelo Animado + Camara - Raylib");
    SetTargetFPS(60);

    Vector3 cam_pos = { 0.0f, 4.0f, 10.0f };
    Vector3 cam_target = { 0.0f, 1.0f, 0.0f };
    float fov = 45.0f;

    bool cam_cargada = CargarCamaraGuardada(CONFIG_JUEGO_PATH, &cam_pos, &cam_target, &fov);

    Vector3 dir_inicial = Vector3Subtract(cam_target, cam_pos);
    float dist_inicial = Vector3Length(dir_inicial);
    float yaw = -90.0f * DEG2RAD;
    float pitch = -0.15f;

    if (cam_cargada && dist_inicial > 1e-4f) {
        Vector3 n = Vector3Scale(dir_inicial, 1.0f / dist_inicial);
        pitch = asinf(Clamp(n.y, -0.99f, 0.99f));
        yaw = atan2f(n.z, n.x);
    }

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

    bool cfg_mapa_ok = LoadGlbConfigByKey(CONFIG_JUEGO_PATH, "assets", "MAPA", &cfg_mapa);
    bool mapa_ok = cfg_mapa_ok && LoadGlbMap(&mapa, cfg_mapa.filepath, cfg_mapa.position, cfg_mapa.scale);

    bool cfg_pers_ok = LoadGlbConfigByKey(CONFIG_JUEGO_PATH, "assets", "PERSONAJE", &cfg_personaje);
    bool personaje_ok = cfg_pers_ok && LoadGlbMap(&personaje, cfg_personaje.filepath, cfg_personaje.position, cfg_personaje.scale);

    AnimatedFaceModel modelo = { 0 };
    bool modelo_ok = LoadAnimatedFaceModel(&modelo, "assets/rostro.txt", "assets/chess.png");

    Vector3 modelo_pos = { 0.0f, 1.0f, -2.0f };
    float modelo_scale = 1.0f;
    float modelo_rot_x = 0.0f;
    float modelo_rot_y = 0.0f;
    bool modelo_cargado_pos = CargarUbicacionModelo(CONFIG_JUEGO_PATH, CFG_CLAVE_MODELO_INI, &modelo_pos, &modelo_scale, &modelo_rot_x, &modelo_rot_y);

    bool modo_objeto = false; // false = Camara, true = Objeto

    int extra_shapes = modelo.num_shapes > 1 ? modelo.num_shapes - 1 : 0;
    float pesos[16] = { 0 };

    float aviso_cam_timer = 0.0f;
    bool ultimo_cam_ok = false;

    float aviso_mod_timer = 0.0f;
    bool ultimo_mod_ok = false;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (aviso_cam_timer > 0.0f) aviso_cam_timer -= dt;
        if (aviso_mod_timer > 0.0f) aviso_mod_timer -= dt;

        // Alternar entre modo CAMARA y modo OBJETO con TAB
        if (IsKeyPressed(KEY_TAB)) {
            modo_objeto = !modo_objeto;
        }

        if (!modo_objeto) {
            // --- MODO CAMARA: Posicion, Rotacion y Escala (FOV) ---
            float vel_pos_cam = 6.0f;
            float vel_rot_cam = 1.8f;
            float vel_fov = 35.0f;

            if (IsKeyDown(KEY_LEFT))  yaw -= vel_rot_cam * dt;
            if (IsKeyDown(KEY_RIGHT)) yaw += vel_rot_cam * dt;
            if (IsKeyDown(KEY_UP))    pitch += vel_rot_cam * 0.7f * dt;
            if (IsKeyDown(KEY_DOWN))  pitch -= vel_rot_cam * 0.7f * dt;
            pitch = Clamp(pitch, -1.45f, 1.45f);

            Vector3 forward = {
                cosf(pitch) * cosf(yaw),
                sinf(pitch),
                cosf(pitch) * sinf(yaw)
            };
            forward = Vector3Normalize(forward);
            Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));

            if (IsKeyDown(KEY_W)) cam_pos = Vector3Add(cam_pos, Vector3Scale(forward, vel_pos_cam * dt));
            if (IsKeyDown(KEY_S)) cam_pos = Vector3Subtract(cam_pos, Vector3Scale(forward, vel_pos_cam * dt));
            if (IsKeyDown(KEY_D)) cam_pos = Vector3Add(cam_pos, Vector3Scale(right, vel_pos_cam * dt));
            if (IsKeyDown(KEY_A)) cam_pos = Vector3Subtract(cam_pos, Vector3Scale(right, vel_pos_cam * dt));
            if (IsKeyDown(KEY_Q) || IsKeyDown(KEY_R)) cam_pos.y += vel_pos_cam * dt;
            if (IsKeyDown(KEY_E) || IsKeyDown(KEY_F)) cam_pos.y -= vel_pos_cam * dt;

            if (IsKeyDown(KEY_MINUS) || IsKeyDown(KEY_Z)) fov -= vel_fov * dt;
            if (IsKeyDown(KEY_EQUAL) || IsKeyDown(KEY_X)) fov += vel_fov * dt;
            fov = Clamp(fov, 15.0f, 110.0f);

            camera.position = cam_pos;
            camera.target = Vector3Add(cam_pos, forward);
            camera.fovy = fov;
        } else {
            // --- MODO OBJETO: Traslacion relativa al objeto, Rotacion y Escala ---
            float vel_pos_obj = 4.0f;
            float vel_rot_obj = 90.0f;
            float vel_esc_obj = 1.0f;

            if (IsKeyDown(KEY_LEFT))  modelo_rot_y -= vel_rot_obj * dt;
            if (IsKeyDown(KEY_RIGHT)) modelo_rot_y += vel_rot_obj * dt;
            if (IsKeyDown(KEY_UP))    modelo_rot_x -= vel_rot_obj * dt;
            if (IsKeyDown(KEY_DOWN))  modelo_rot_x += vel_rot_obj * dt;

            // Ejes locales del objeto segun su rotacion en Y
            float ry_rad = DEG2RAD * modelo_rot_y;
            Vector3 obj_forward = Vector3Normalize((Vector3){ sinf(ry_rad), 0.0f, cosf(ry_rad) });
            Vector3 obj_right   = Vector3Normalize((Vector3){ cosf(ry_rad), 0.0f, -sinf(ry_rad) });
            Vector3 obj_up      = { 0.0f, 1.0f, 0.0f };

            if (IsKeyDown(KEY_W)) modelo_pos = Vector3Add(modelo_pos, Vector3Scale(obj_forward, vel_pos_obj * dt));
            if (IsKeyDown(KEY_S)) modelo_pos = Vector3Subtract(modelo_pos, Vector3Scale(obj_forward, vel_pos_obj * dt));
            if (IsKeyDown(KEY_D)) modelo_pos = Vector3Add(modelo_pos, Vector3Scale(obj_right, vel_pos_obj * dt));
            if (IsKeyDown(KEY_A)) modelo_pos = Vector3Subtract(modelo_pos, Vector3Scale(obj_right, vel_pos_obj * dt));

            // Subir / bajar en el eje Y del objeto con Q / E o R / F
            if (IsKeyDown(KEY_Q) || IsKeyDown(KEY_R)) modelo_pos = Vector3Add(modelo_pos, Vector3Scale(obj_up, vel_pos_obj * dt));
            if (IsKeyDown(KEY_E) || IsKeyDown(KEY_F)) modelo_pos = Vector3Subtract(modelo_pos, Vector3Scale(obj_up, vel_pos_obj * dt));

            if (IsKeyDown(KEY_MINUS) || IsKeyDown(KEY_LEFT_BRACKET))  modelo_scale -= vel_esc_obj * dt;
            if (IsKeyDown(KEY_EQUAL) || IsKeyDown(KEY_RIGHT_BRACKET)) modelo_scale += vel_esc_obj * dt;
            modelo_scale = Clamp(modelo_scale, 0.05f, 20.0f);
        }

        // Pesos de Shape Keys (1/2 y 3/4)
        if (modelo_ok && extra_shapes > 0) {
            if (IsKeyDown(KEY_ONE)) pesos[0] += dt * 1.5f;
            if (IsKeyDown(KEY_TWO)) pesos[0] -= dt * 1.5f;
            pesos[0] = Clamp(pesos[0], 0.0f, 1.0f);

            if (extra_shapes >= 2) {
                if (IsKeyDown(KEY_THREE)) pesos[1] += dt * 1.5f;
                if (IsKeyDown(KEY_FOUR))  pesos[1] -= dt * 1.5f;
                pesos[1] = Clamp(pesos[1], 0.0f, 1.0f);
            }

            ApplyShapeWeights(&modelo, pesos);
        }

        // Exportar camara con C y modelo con G
        if (IsKeyPressed(KEY_C)) {
            ultimo_cam_ok = GuardarCamaraInicial(CONFIG_JUEGO_PATH, camera.position, camera.target, camera.fovy);
            aviso_cam_timer = 2.5f;
        }
        if (IsKeyPressed(KEY_G)) {
            ultimo_mod_ok = GuardarUbicacionModelo(CONFIG_JUEGO_PATH, CFG_CLAVE_MODELO_INI, modelo_pos, modelo_scale, modelo_rot_x, modelo_rot_y);
            modelo_cargado_pos = ultimo_mod_ok;
            aviso_mod_timer = 2.5f;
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
                if (modelo_ok) {
                    modelo.model.transform = MatrixMultiply(
                        MatrixRotateX(DEG2RAD * modelo_rot_x),
                        MatrixRotateY(DEG2RAD * modelo_rot_y)
                    );
                    DrawAnimatedFaceModel(&modelo, modelo_pos, modelo_scale, WHITE);
                    modelo.model.transform = MatrixIdentity();
                }
            EndMode3D();

            DrawText(TextFormat("MODO ACTUAL: [%s] (TAB para cambiar) | Obj: %s",
                     modo_objeto ? "OBJETO" : "CAMARA",
                     modelo_cargado_pos ? "[Guardado]" : "[Default]"),
                     15, 15, 20, modo_objeto ? SKYBLUE : GREEN);
            DrawText(TextFormat("Cam Pos: (%.2f, %.2f, %.2f) FOV: %.1f | Obj Pos: (%.2f, %.2f, %.2f) Esc: %.2f Rot: (%.0f, %.0f)",
                     camera.position.x, camera.position.y, camera.position.z, camera.fovy,
                     modelo_pos.x, modelo_pos.y, modelo_pos.z, modelo_scale, modelo_rot_x, modelo_rot_y),
                     15, 42, 15, RAYWHITE);
            DrawText("WASD + Q/E(R/F): Mover (Relativo en Obj) | Flechas: Rotar | -/=: Escala/FOV | C: Cam | G: Obj",
                     15, 64, 15, YELLOW);

            if (aviso_cam_timer > 0.0f) {
                DrawText(ultimo_cam_ok ? "CAMARA guardada en assets/config.txt" : "Error al guardar camara",
                         15, 88, 18, ultimo_cam_ok ? GREEN : RED);
            }
            if (aviso_mod_timer > 0.0f) {
                DrawText(ultimo_mod_ok ? "MODELO_INICIAL guardado en assets/config.txt" : "Error al guardar ubicacion",
                         15, 112, 18, ultimo_mod_ok ? SKYBLUE : RED);
            }
        EndDrawing();
    }

    if (modelo_ok) UnloadAnimatedFaceModel(&modelo);
    if (personaje_ok) UnloadGlbMap(&personaje);
    if (mapa_ok) UnloadGlbMap(&mapa);
    CloseWindow();
    return 0;
}
