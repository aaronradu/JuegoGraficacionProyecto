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

static bool CargarUbicacionModelo(const char *path, Vector3 *out_pos, float *out_scale, float *out_rot_x, float *out_rot_y) {
    FILE *f = fopen(path, "r");
    if (!f) return false;

    char line[512];
    while (fgets(line, sizeof(line), f) != NULL) {
        char *p = line;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p == '\0' || *p == '#') continue;

        float x, y, z, scale = 1.0f, rx = 0.0f, ry = 0.0f;
        int count = sscanf(p, "%f %f %f %f %f %f", &x, &y, &z, &scale, &rx, &ry);
        if (count >= 3) {
            *out_pos = (Vector3){ x, y, z };
            if (count >= 4 && scale > 0.0f) {
                *out_scale = scale;
            }
            if (count >= 5) *out_rot_x = rx;
            if (count >= 6) *out_rot_y = ry;
            fclose(f);
            return true;
        }
    }

    fclose(f);
    return false;
}

static bool ExportarUbicacionModelo(const char *path, Vector3 pos, float scale, float rot_x, float rot_y) {
    FILE *f = fopen(path, "w");
    if (!f) {
        TraceLog(LOG_ERROR, "No se pudo guardar la ubicacion del modelo en %s", path);
        return false;
    }

    fprintf(f, "# Ubicacion del modelo animado exportada desde Raylib\n");
    fprintf(f, "# Formato: X Y Z ESCALA ROT_X ROT_Y\n");
    fprintf(f, "%.4f %.4f %.4f %.4f %.2f %.2f\n", pos.x, pos.y, pos.z, scale, rot_x, rot_y);

    fclose(f);
    printf("Modelo exportado a %s -> Pos: (%.2f, %.2f, %.2f) | Escala: %.2f | Rot: (%.1f, %.1f)\n",
           path, pos.x, pos.y, pos.z, scale, rot_x, rot_y);
    return true;
}

int main(void) {
    InitWindow(960, 640, "Prueba GLB + Modelo Animado + Camara - Raylib");
    SetTargetFPS(60);

    Vector3 cam_pos = { 0.0f, 4.0f, 10.0f };
    Vector3 cam_target = { 0.0f, 1.0f, 0.0f };
    float fov = 45.0f;

    bool cam_cargada = CargarCamaraGuardada("assets/camara_inicial.txt", &cam_pos, &cam_target, &fov);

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

    bool cfg_mapa_ok = LoadGlbConfigByKey("assets/mapa_actual.txt", "assets", "MAPA", &cfg_mapa);
    bool mapa_ok = cfg_mapa_ok && LoadGlbMap(&mapa, cfg_mapa.filepath, cfg_mapa.position, cfg_mapa.scale);

    bool cfg_pers_ok = LoadGlbConfigByKey("assets/mapa_actual.txt", "assets", "PERSONAJE", &cfg_personaje);
    bool personaje_ok = cfg_pers_ok && LoadGlbMap(&personaje, cfg_personaje.filepath, cfg_personaje.position, cfg_personaje.scale);

    AnimatedFaceModel modelo = { 0 };
    bool modelo_ok = LoadAnimatedFaceModel(&modelo, "assets/rostro.txt", "assets/chess.png");

    Vector3 modelo_pos = { 0.0f, 1.0f, -2.0f };
    float modelo_scale = 1.0f;
    float modelo_rot_x = 0.0f;
    float modelo_rot_y = 0.0f;
    bool modelo_cargado_pos = CargarUbicacionModelo("assets/ubicacion_modelo.txt", &modelo_pos, &modelo_scale, &modelo_rot_x, &modelo_rot_y);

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
            ultimo_cam_ok = ExportarCamaraInicial("assets/camara_inicial.txt", camera);
            aviso_cam_timer = 2.5f;
        }
        if (IsKeyPressed(KEY_G)) {
            ultimo_mod_ok = ExportarUbicacionModelo("assets/ubicacion_modelo.txt", modelo_pos, modelo_scale, modelo_rot_x, modelo_rot_y);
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
                DrawText(ultimo_cam_ok ? "Camara guardada en assets/camara_inicial.txt" : "Error al guardar camara",
                         15, 88, 18, ultimo_cam_ok ? GREEN : RED);
            }
            if (aviso_mod_timer > 0.0f) {
                DrawText(ultimo_mod_ok ? "Ubicacion guardada en assets/ubicacion_modelo.txt" : "Error al guardar ubicacion",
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
