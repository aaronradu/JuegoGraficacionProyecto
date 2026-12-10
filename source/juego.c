#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "raylib.h"
#include "raymath.h"
#include "ConstruirModelo.h"
#include "MapaGLB.h"
//hola
#define MAX_CAJAS_OBSTACULO 2

typedef enum {
    SECCION_1_ANIMACION = 0,
    SECCION_2_JUEGO,
    SECCION_3_FIN
} SeccionJuego;

typedef struct {
    bool activo;
    Vector3 pos;
    Vector3 vel;
    float vida;
} Huevo;

typedef struct {
    bool activa;
    bool es_caja_arriba; // true = altura de salto, false = altura del pollo
    Vector3 pos;
    Vector3 tam;
    float min_eje;
    float max_eje;
    float velocidad;
    int dir; // -1 o 1
} CajaObstaculo;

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
            if (count >= 4 && scale > 0.0f) *out_scale = scale;
            if (count >= 5) *out_rot_x = rx;
            if (count >= 6) *out_rot_y = ry;
            fclose(f);
            return true;
        }
    }

    fclose(f);
    return false;
}

static bool CargarAreaGuardada(const char *path, float *min_x, float *max_x, float *min_z, float *max_z) {
    FILE *f = fopen(path, "r");
    if (!f) return false;

    char line[512];
    while (fgets(line, sizeof(line), f) != NULL) {
        char *p = line;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p == '\0' || *p == '#') continue;

        float x0, x1, z0, z1;
        if (sscanf(p, "%f %f %f %f", &x0, &x1, &z0, &z1) == 4) {
            *min_x = fminf(x0, x1);
            *max_x = fmaxf(x0, x1);
            *min_z = fminf(z0, z1);
            *max_z = fmaxf(z0, z1);
            fclose(f);
            return true;
        }
    }

    fclose(f);
    return false;
}

static void DispararHuevoSinLimite(Huevo **huevos, int *count, int *cap, Vector3 pj_pos, float pj_rot_y) {
    if (!huevos || !count || !cap) return;

    for (int i = 0; i < *count; i++) {
        if (!(*huevos)[i].activo) {
            float dir_z = (fabsf(pj_rot_y - 180.0f) < 1.0f) ? 1.0f : -1.0f;
            (*huevos)[i].activo = true;
            (*huevos)[i].pos = (Vector3){ pj_pos.x, pj_pos.y + 0.5f, pj_pos.z + dir_z * 0.5f };
            (*huevos)[i].vel = (Vector3){ 0.0f, 3.5f, dir_z * 11.0f };
            (*huevos)[i].vida = 5.0f;
            return;
        }
    }

    if (*count >= *cap) {
        int nuevo_cap = (*cap > 0) ? (*cap * 2) : 64;
        Huevo *nuevo = realloc(*huevos, (size_t)nuevo_cap * sizeof(Huevo));
        if (!nuevo) return;
        *huevos = nuevo;
        *cap = nuevo_cap;
    }

    float dir_z = (fabsf(pj_rot_y - 180.0f) < 1.0f) ? 1.0f : -1.0f;
    (*huevos)[*count].activo = true;
    (*huevos)[*count].pos = (Vector3){ pj_pos.x, pj_pos.y + 0.5f, pj_pos.z + dir_z * 0.5f };
    (*huevos)[*count].vel = (Vector3){ 0.0f, 3.5f, dir_z * 11.0f };
    (*huevos)[*count].vida = 5.0f;
    (*count)++;
}

static void InicializarCajasObstaculo(CajaObstaculo cajas[MAX_CAJAS_OBSTACULO], float pj_x, float pj_base_y, float min_z, float max_z) {
    float margen = 0.8f;
    float z_min = fminf(min_z, max_z) + margen;
    float z_max = fmaxf(min_z, max_z) - margen;
    if (z_max <= z_min) {
        z_min = min_z;
        z_max = max_z;
    }

    // Caja 0: ARRIBA (a la altura de salto, permite pasar por debajo sin saltar)
    cajas[0].activa = true;
    cajas[0].es_caja_arriba = true;
    cajas[0].tam = (Vector3){ 1.2f, 0.7f, 1.2f };
    cajas[0].pos = (Vector3){ pj_x, pj_base_y + 1.85f, z_min + 1.0f };
    cajas[0].min_eje = z_min;
    cajas[0].max_eje = z_max;
    cajas[0].velocidad = 3.6f;
    cajas[0].dir = 1;

    // Caja 1: ABAJO (a la altura del pollo, se puede saltar con ESPACIO)
    cajas[1].activa = true;
    cajas[1].es_caja_arriba = false;
    cajas[1].tam = (Vector3){ 1.2f, 0.8f, 1.2f };
    cajas[1].pos = (Vector3){ pj_x, pj_base_y + 0.4f, z_max - 1.0f };
    cajas[1].min_eje = z_min;
    cajas[1].max_eje = z_max;
    cajas[1].velocidad = 3.0f;
    cajas[1].dir = -1;
}

static BoundingBox ObtenerBoundingBoxCaja(const CajaObstaculo *c) {
    return (BoundingBox){
        .min = (Vector3){ c->pos.x - c->tam.x * 0.5f, c->pos.y - c->tam.y * 0.5f, c->pos.z - c->tam.z * 0.5f },
        .max = (Vector3){ c->pos.x + c->tam.x * 0.5f, c->pos.y + c->tam.y * 0.5f, c->pos.z + c->tam.z * 0.5f }
    };
}

static BoundingBox ObtenerBoundingBoxPollo(Vector3 pj_pos) {
    Vector3 tam_pj = { 0.7f, 0.9f, 0.7f };
    return (BoundingBox){
        .min = (Vector3){ pj_pos.x - tam_pj.x * 0.5f, pj_pos.y, pj_pos.z - tam_pj.z * 0.5f },
        .max = (Vector3){ pj_pos.x + tam_pj.x * 0.5f, pj_pos.y + tam_pj.y, pj_pos.z + tam_pj.z * 0.5f }
    };
}

static bool ResolverColisionTangiblePollo(Vector3 *pj_pos, float *pj_vel_y, bool *en_suelo, float pj_base_y, const CajaObstaculo *c) {
    if (!c || !c->activa) return false;

    BoundingBox pj_box = ObtenerBoundingBoxPollo(*pj_pos);
    BoundingBox c_box = ObtenerBoundingBoxCaja(c);

    if (!CheckCollisionBoxes(pj_box, c_box)) {
        return false;
    }

    float overlap_x = fminf(pj_box.max.x, c_box.max.x) - fmaxf(pj_box.min.x, c_box.min.x);
    float overlap_y = fminf(pj_box.max.y, c_box.max.y) - fmaxf(pj_box.min.y, c_box.min.y);
    float overlap_z = fminf(pj_box.max.z, c_box.max.z) - fmaxf(pj_box.min.z, c_box.min.z);

    if (overlap_y <= overlap_x && overlap_y <= overlap_z) {
        if (pj_pos->y + 0.45f >= c->pos.y) {
            pj_pos->y = c_box.max.y;
            if (*pj_vel_y < 0.0f) *pj_vel_y = 0.0f;
            *en_suelo = true;
        } else {
            pj_pos->y = c_box.min.y - 0.9f;
            if (*pj_vel_y > 0.0f) *pj_vel_y = 0.0f;
        }
    } else if (overlap_z <= overlap_x && overlap_z <= overlap_y) {
        if (pj_pos->z < c->pos.z) {
            pj_pos->z = c_box.min.z - 0.35f;
        } else {
            pj_pos->z = c_box.max.z + 0.35f;
        }
    } else {
        if (pj_pos->x < c->pos.x) {
            pj_pos->x = c_box.min.x - 0.35f;
        } else {
            pj_pos->x = c_box.max.x + 0.35f;
        }
    }

    if (pj_pos->y < pj_base_y) {
        pj_pos->y = pj_base_y;
        *pj_vel_y = 0.0f;
        *en_suelo = true;
    }

    return true;
}

static void DibujarBarraVidaPollo(float vida_actual, float vida_max) {
    float ratio = (vida_max > 0.0f) ? Clamp(vida_actual / vida_max, 0.0f, 1.0f) : 0.0f;
    int x = 15;
    int y = 72;
    int ancho = 240;
    int alto = 22;

    DrawRectangle(x, y, ancho, alto, (Color){ 40, 45, 55, 255 });
    Color color_vida = (ratio > 0.5f) ? GREEN : (ratio > 0.25f ? ORANGE : RED);
    DrawRectangle(x + 2, y + 2, (int)((ancho - 4) * ratio), alto - 4, color_vida);
    DrawRectangleLines(x, y, ancho, alto, RAYWHITE);
    DrawText(TextFormat("Vida Pollo: %.0f / %.0f", vida_actual, vida_max), x + 8, y + 3, 16, RAYWHITE);
}

static void DibujarBarraVidaJefe(float vida_actual, float vida_max) {
    float ratio = (vida_max > 0.0f) ? Clamp(vida_actual / vida_max, 0.0f, 1.0f) : 0.0f;
    int ancho = 360;
    int alto = 24;
    int x = (GetScreenWidth() - ancho) / 2;
    int y = 18;

    DrawRectangle(x, y, ancho, alto, (Color){ 45, 25, 30, 255 });
    DrawRectangle(x + 2, y + 2, (int)((ancho - 4) * ratio), alto - 4, MAROON);
    DrawRectangleLines(x, y, ancho, alto, GOLD);
    DrawText(TextFormat("Jefe: %.0f / %.0f", vida_actual, vida_max), x + 10, y + 4, 16, RAYWHITE);
}

int main(void) {
    InitWindow(960, 640, "Juego - Raylib");
    SetTargetFPS(60);

    Vector3 cam_pos = { 0.0f, 4.0f, 10.0f };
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

    AnimatedFaceModel modelo = { 0 };
    bool modelo_ok = LoadAnimatedFaceModel(&modelo, "assets/rostro.txt", "assets/chess.png");
    int extra_shapes = modelo.num_shapes > 1 ? modelo.num_shapes - 1 : 0;
    float pesos[16] = { 0 };

    Vector3 mod_ini_pos = { 0.0f, 1.0f, -2.0f };
    float mod_ini_scale = 1.0f;
    float mod_ini_rx = 0.0f;
    float mod_ini_ry = 0.0f;
    CargarUbicacionModelo("assets/ubicacion_modelo.txt", &mod_ini_pos, &mod_ini_scale, &mod_ini_rx, &mod_ini_ry);

    Vector3 mod_fin_pos = mod_ini_pos;
    float mod_fin_scale = mod_ini_scale;
    float mod_fin_rx = mod_ini_rx;
    float mod_fin_ry = mod_ini_ry;
    CargarUbicacionModelo("assets/ubicacion_final_modelo.txt", &mod_fin_pos, &mod_fin_scale, &mod_fin_rx, &mod_fin_ry);

    float area_min_x = -5.0f;
    float area_max_x =  5.0f;
    float area_min_z = -5.0f;
    float area_max_z =  5.0f;
    CargarAreaGuardada("assets/area_juego.txt", &area_min_x, &area_max_x, &area_min_z, &area_max_z);

    Vector3 pj_pos = personaje_ok ? personaje.position : (Vector3){ 0.0f, 0.0f, 0.0f };
    pj_pos.x = Clamp(pj_pos.x, area_min_x, area_max_x);
    pj_pos.z = Clamp(pj_pos.z, area_min_z, area_max_z);
    float pj_base_y = pj_pos.y;
    float pj_vel_y = 0.0f;
    bool en_suelo = true;
    float pj_rot_y = 0.0f;

    float vida_max = 100.0f;
    float vida_pollo = vida_max;
    float invuln_pollo_timer = 0.0f;

    float vida_jefe_max = 100.0f;
    float vida_jefe = vida_jefe_max;

    const float cadencia_disparo = 0.55f;
    float cooldown_disparo = 0.0f;

    CajaObstaculo cajas[MAX_CAJAS_OBSTACULO] = { 0 };
    InicializarCajasObstaculo(cajas, pj_pos.x, pj_base_y, area_min_z, area_max_z);

    Huevo *huevos = NULL;
    int num_huevos = 0;
    int cap_huevos = 0;

    SeccionJuego seccion = SECCION_1_ANIMACION;
    // Mitad de duracion (5.0 s en vez de 10.0 s) con animacion al doble de velocidad
    const float duracion_sec1 = 5.0f;
    const float velocidad_anim_sec1 = 2.0f;
    const float duracion_ultimo_tramo_sk = 0.5f; // Ultimo tramo equivalente al ultimo segundo al doble de velocidad
    float tiempo_sec1 = 0.0f;
    float tiempo_sec2 = 60.0f;
    float cartel_round1_timer = 0.0f;

    Vector3 mod_actual_pos = mod_ini_pos;
    float mod_actual_scale = mod_ini_scale;
    float mod_actual_rx = mod_ini_rx;
    float mod_actual_ry = mod_ini_ry;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        if (cartel_round1_timer > 0.0f) {
            cartel_round1_timer -= dt;
            if (cartel_round1_timer < 0.0f) cartel_round1_timer = 0.0f;
        }
        if (invuln_pollo_timer > 0.0f) {
            invuln_pollo_timer -= dt;
            if (invuln_pollo_timer < 0.0f) invuln_pollo_timer = 0.0f;
        }
        if (cooldown_disparo > 0.0f) {
            cooldown_disparo -= dt;
            if (cooldown_disparo < 0.0f) cooldown_disparo = 0.0f;
        }

        if (seccion == SECCION_1_ANIMACION) {
            tiempo_sec1 += dt * velocidad_anim_sec1;
            float t_general = Clamp(tiempo_sec1 / duracion_sec1, 0.0f, 1.0f);

            mod_actual_pos = Vector3Lerp(mod_ini_pos, mod_fin_pos, t_general);
            mod_actual_scale = Lerp(mod_ini_scale, mod_fin_scale, t_general);
            mod_actual_rx = Lerp(mod_ini_rx, mod_fin_rx, t_general);
            mod_actual_ry = Lerp(mod_ini_ry, mod_fin_ry, t_general);

            float inicio_sk = duracion_sec1 - duracion_ultimo_tramo_sk;
            float t_sk = 0.0f;
            if (tiempo_sec1 >= inicio_sk) {
                t_sk = Clamp((tiempo_sec1 - inicio_sk) / duracion_ultimo_tramo_sk, 0.0f, 1.0f);
            }

            if (modelo_ok && extra_shapes > 0) {
                for (int i = 0; i < extra_shapes && i < 16; i++) pesos[i] = 0.0f;
                pesos[0] = t_sk;
                ApplyShapeWeights(&modelo, pesos);
            }

            if (tiempo_sec1 >= duracion_sec1 || IsKeyPressed(KEY_ENTER)) {
                mod_actual_pos = mod_fin_pos;
                mod_actual_scale = mod_fin_scale;
                mod_actual_rx = mod_fin_rx;
                mod_actual_ry = mod_fin_ry;
                if (modelo_ok && extra_shapes > 0) {
                    pesos[0] = 1.0f;
                    ApplyShapeWeights(&modelo, pesos);
                }
                tiempo_sec2 = 60.0f;
                vida_pollo = vida_max;
                vida_jefe = vida_jefe_max;
                invuln_pollo_timer = 0.0f;
                cooldown_disparo = 0.0f;
                InicializarCajasObstaculo(cajas, pj_pos.x, pj_base_y, area_min_z, area_max_z);
                cartel_round1_timer = 2.0f;
                seccion = SECCION_2_JUEGO;
            }
        } else if (seccion == SECCION_2_JUEGO) {
            tiempo_sec2 -= dt;
            if (tiempo_sec2 <= 0.0f) {
                tiempo_sec2 = 0.0f;
                seccion = SECCION_3_FIN;
            }

            float vel_z = 5.0f;
            if (IsKeyDown(KEY_D)) {
                pj_pos.z -= vel_z * dt;
                pj_rot_y = 0.0f;
            }
            if (IsKeyDown(KEY_A)) {
                pj_pos.z += vel_z * dt;
                pj_rot_y = 180.0f;
            }

            if (IsKeyPressed(KEY_SPACE) && en_suelo) {
                pj_vel_y = 7.5f;
                en_suelo = false;
            }

            if (IsKeyDown(KEY_S) && cooldown_disparo <= 0.0f) {
                DispararHuevoSinLimite(&huevos, &num_huevos, &cap_huevos, pj_pos, pj_rot_y);
                cooldown_disparo = cadencia_disparo;
            }

            float gravedad = -18.0f;
            pj_vel_y += gravedad * dt;
            pj_pos.y += pj_vel_y * dt;

            if (pj_pos.y <= pj_base_y) {
                pj_pos.y = pj_base_y;
                pj_vel_y = 0.0f;
                en_suelo = true;
            }

            pj_pos.x = Clamp(pj_pos.x, area_min_x, area_max_x);
            pj_pos.z = Clamp(pj_pos.z, area_min_z, area_max_z);

            for (int c = 0; c < MAX_CAJAS_OBSTACULO; c++) {
                if (!cajas[c].activa) continue;
                cajas[c].pos.x = pj_pos.x;
                cajas[c].pos.z += cajas[c].dir * cajas[c].velocidad * dt;

                if (cajas[c].pos.z >= cajas[c].max_eje) {
                    cajas[c].pos.z = cajas[c].max_eje;
                    cajas[c].dir = -1;
                } else if (cajas[c].pos.z <= cajas[c].min_eje) {
                    cajas[c].pos.z = cajas[c].min_eje;
                    cajas[c].dir = 1;
                }

                if (ResolverColisionTangiblePollo(&pj_pos, &pj_vel_y, &en_suelo, pj_base_y, &cajas[c])) {
                    if (invuln_pollo_timer <= 0.0f) {
                        vida_pollo -= 34.0f;
                        invuln_pollo_timer = 0.8f;
                        if (vida_pollo <= 0.0f) {
                            vida_pollo = 0.0f;
                            seccion = SECCION_3_FIN;
                        }
                    }
                }
            }

            pj_pos.x = Clamp(pj_pos.x, area_min_x, area_max_x);
            pj_pos.z = Clamp(pj_pos.z, area_min_z, area_max_z);

            float radio_huevo = 0.16f;
            for (int i = 0; i < num_huevos; i++) {
                if (huevos[i].activo) {
                    huevos[i].vida -= dt;
                    huevos[i].vel.y += gravedad * dt;
                    huevos[i].pos = Vector3Add(huevos[i].pos, Vector3Scale(huevos[i].vel, dt));

                    bool golpeo = false;
                    for (int c = 0; c < MAX_CAJAS_OBSTACULO; c++) {
                        if (!cajas[c].activa) continue;
                        BoundingBox box = ObtenerBoundingBoxCaja(&cajas[c]);
                        if (CheckCollisionBoxSphere(box, huevos[i].pos, radio_huevo)) {
                            vida_jefe -= 10.0f;
                            if (vida_jefe < 0.0f) vida_jefe = 0.0f;
                            golpeo = true;
                            break;
                        }
                    }

                    if (golpeo || huevos[i].pos.y <= pj_base_y || huevos[i].vida <= 0.0f) {
                        huevos[i].activo = false;
                    }
                }
            }

            if (vida_jefe <= 0.0f) {
                seccion = SECCION_3_FIN;
            }
        } else if (seccion == SECCION_3_FIN) {
            if (IsKeyPressed(KEY_R)) {
                tiempo_sec1 = 0.0f;
                tiempo_sec2 = 60.0f;
                cartel_round1_timer = 0.0f;
                vida_pollo = vida_max;
                vida_jefe = vida_jefe_max;
                invuln_pollo_timer = 0.0f;
                cooldown_disparo = 0.0f;
                pj_pos = personaje_ok ? personaje.position : (Vector3){ 0.0f, 0.0f, 0.0f };
                pj_pos.x = Clamp(pj_pos.x, area_min_x, area_max_x);
                pj_pos.z = Clamp(pj_pos.z, area_min_z, area_max_z);
                pj_vel_y = 0.0f;
                en_suelo = true;
                pj_rot_y = 0.0f;
                InicializarCajasObstaculo(cajas, pj_pos.x, pj_base_y, area_min_z, area_max_z);
                for (int i = 0; i < num_huevos; i++) huevos[i].activo = false;
                for (int i = 0; i < 16; i++) pesos[i] = 0.0f;
                seccion = SECCION_1_ANIMACION;
            }
        }

        BeginDrawing();
            ClearBackground((Color){ 25, 30, 40, 255 });

            if (seccion == SECCION_3_FIN) {
                const char *titulo = "Fin de juego";
                int ancho = MeasureText(titulo, 48);
                DrawText(titulo, (GetScreenWidth() - ancho) / 2, GetScreenHeight() / 2 - 40, 48, RAYWHITE);

                const char *sub = "Presiona R para reiniciar";
                int ancho_sub = MeasureText(sub, 20);
                DrawText(sub, (GetScreenWidth() - ancho_sub) / 2, GetScreenHeight() / 2 + 25, 20, YELLOW);
            } else {
                BeginMode3D(camera);
                    DrawGrid(20, 1.0f);

                    if (mapa_ok) {
                        DrawGlbMap(&mapa, WHITE);
                    }

                    if (personaje_ok) {
                        Color tint_pj = (invuln_pollo_timer > 0.0f) ? RED : WHITE;
                        personaje.model.transform = MatrixRotateY(DEG2RAD * pj_rot_y);
                        DrawModel(personaje.model, pj_pos, personaje.scale, tint_pj);
                        personaje.model.transform = MatrixIdentity();
                    }

                    for (int c = 0; c < MAX_CAJAS_OBSTACULO; c++) {
                        if (cajas[c].activa) {
                            Color col_caja = cajas[c].es_caja_arriba ? SKYBLUE : ORANGE;
                            DrawCubeV(cajas[c].pos, cajas[c].tam, col_caja);
                            DrawCubeWiresV(cajas[c].pos, cajas[c].tam, RAYWHITE);
                        }
                    }

                    for (int i = 0; i < num_huevos; i++) {
                        if (huevos[i].activo) {
                            DrawSphere(huevos[i].pos, 0.16f, RAYWHITE);
                        }
                    }

                    if (modelo_ok) {
                        modelo.model.transform = MatrixMultiply(
                            MatrixRotateX(DEG2RAD * mod_actual_rx),
                            MatrixRotateY(DEG2RAD * mod_actual_ry)
                        );
                        DrawAnimatedFaceModel(&modelo, mod_actual_pos, mod_actual_scale, WHITE);
                        modelo.model.transform = MatrixIdentity();
                    }
                EndMode3D();

                if (seccion == SECCION_1_ANIMACION) {
                    DrawText(TextFormat("SECCION 1 (2x): %.1f / %.1f s", tiempo_sec1, duracion_sec1),
                             15, 15, 20, SKYBLUE);
                    DrawText("ENTER para saltar a ROUND 1", 15, 42, 16, YELLOW);
                } else if (seccion == SECCION_2_JUEGO) {
                    DibujarBarraVidaJefe(vida_jefe, vida_jefe_max);
                    DrawText(TextFormat("SECCION 2 | Tiempo restante: %.1f s", tiempo_sec2),
                             15, 15, 22, GREEN);
                    DrawText("D: Adelante | A: Atras | ESPACIO: Saltar | S: Disparar huevo",
                             15, 44, 16, YELLOW);
                    DibujarBarraVidaPollo(vida_pollo, vida_max);

                    if (cartel_round1_timer > 0.0f) {
                        const char *round_txt = "ROUND 1";
                        int w_txt = MeasureText(round_txt, 56);
                        int x_txt = (GetScreenWidth() - w_txt) / 2;
                        int y_txt = GetScreenHeight() / 2 - 40;
                        DrawRectangle(x_txt - 24, y_txt - 12, w_txt + 48, 80, Fade(BLACK, 0.65f));
                        DrawText(round_txt, x_txt, y_txt, 56, GOLD);
                    }
                }
            }
        EndDrawing();
    }

    free(huevos);
    if (modelo_ok) UnloadAnimatedFaceModel(&modelo);
    if (personaje_ok) UnloadGlbMap(&personaje);
    if (mapa_ok) UnloadGlbMap(&mapa);
    CloseWindow();
    return 0;
}
