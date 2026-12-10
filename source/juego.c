#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "ConstruirModelo.h"
#include "MapaGLB.h"

#define MAX_MANOS_OBSTACULO 2
#define TOTAL_RONDAS 3

typedef enum {
    SECCION_MENU = 0,
    SECCION_ANIM_ENTRADA_GAVIOTA,
    SECCION_1_ANIMACION,
    SECCION_PAUSA_ANIMACION,
    SECCION_2_GAVIOTA,
    SECCION_3_POLLO,
    SECCION_PAUSA,
    SECCION_ANIM_VICTORIA_GAVIOTA,
    SECCION_ANIM_VICTORIA,
    SECCION_ANIM_DERROTA_GAVIOTA,
    SECCION_ANIM_DERROTA_POLLO,
    SECCION_VICTORIA,
    SECCION_DERROTA
} SeccionJuego;

typedef struct {
    bool activo;
    bool es_azul;
    bool gallina_lo_esquiva;
    Vector3 pos;
    Vector3 vel;
    float vida;
} Huevo;

typedef struct {
    bool activa;
    bool es_mano_arriba;   // true = altura de salto, false = altura del pollo
    bool espejo_eje_mov;   // true = escala -1 en la direccion en que se mueven (eje Z)
    Vector3 pos;
    Vector3 tam_colision;
    float escala_visual;
    float rot_z;           // Rotacion actual sobre el eje Z
    float min_eje;
    float max_eje;
    float velocidad_base;
    float velocidad;
    int dir; // -1 o 1
} ManoObstaculo;

typedef struct {
    int numero;
    float mult_velocidad_manos;
    float cadencia_disparo;
    float vida_jefe;
    float duracion_segundos;
} ConfigRondaPollo;

typedef struct {
    int numero;
    float vel_gallina;
    float cadencia_disparo;
    float duracion_segundos;
} ConfigRondaGaviota;

static ConfigRondaGaviota ObtenerConfigRondaGaviota(int ronda) {
    if (ronda <= 1) {
        return (ConfigRondaGaviota){
            .numero = 1,
            .vel_gallina = 3.0f,
            .cadencia_disparo = 0.95f,
            .duracion_segundos = 15.0f
        };
    } else if (ronda == 2) {
        return (ConfigRondaGaviota){
            .numero = 2,
            .vel_gallina = 4.6f,
            .cadencia_disparo = 0.80f,
            .duracion_segundos = 15.0f
        };
    } else {
        // Ronda 3: gallina rapida y cadencia de huevos azules mas alta
        return (ConfigRondaGaviota){
            .numero = 3,
            .vel_gallina = 6.4f,
            .cadencia_disparo = 0.45f,
            .duracion_segundos = 15.0f
        };
    }
}

static ConfigRondaPollo ObtenerConfigRondaPollo(int ronda) {
    if (ronda <= 1) {
        // Ronda 1 de Fase 2 (4to round global): mas lenta
        return (ConfigRondaPollo){
            .numero = 1,
            .mult_velocidad_manos = 0.65f,
            .cadencia_disparo = 0.55f,
            .vida_jefe = 80.0f,
            .duracion_segundos = 60.0f
        };
    } else if (ronda == 2) {
        return (ConfigRondaPollo){
            .numero = 2,
            .mult_velocidad_manos = 1.0f,
            .cadencia_disparo = 0.55f,
            .vida_jefe = 100.0f,
            .duracion_segundos = 60.0f
        };
    } else {
        return (ConfigRondaPollo){
            .numero = 3,
            .mult_velocidad_manos = 1.25f,
            .cadencia_disparo = 0.25f,
            .vida_jefe = 120.0f,
            .duracion_segundos = 60.0f
        };
    }
}

static int ObtenerProbabilidadEsquiveGallina(float tiempo_restante, float duracion_total) {
    float tiempo_transcurrido = duracion_total - tiempo_restante;
    if (tiempo_transcurrido <= 5.0f) {
        return 95; // Primeros 5 segundos: 95% de esquivar
    } else if (tiempo_restante <= 5.0f) {
        return 50; // Ultimos 5 segundos: 50% de esquivar (50% de no esquivar)
    } else {
        return 80; // Segundos intermedios: 80% de exito al esquivar
    }
}

static void CamaraPorDefecto(Vector3 *out_pos, Vector3 *out_target, float *out_fov) {
    *out_pos = (Vector3){ 0.0f, 4.0f, 10.0f };
    *out_target = (Vector3){ 0.0f, 1.0f, 0.0f };
    *out_fov = 45.0f;
}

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

static void DispararHuevoSinLimite(Huevo **huevos, int *count, int *cap, Vector3 origen, Vector3 vel_inicial, bool es_azul, int prob_esquive_pct) {
    if (!huevos || !count || !cap) return;

    bool esquivable = es_azul ? (GetRandomValue(1, 100) <= prob_esquive_pct) : false;

    for (int i = 0; i < *count; i++) {
        if (!(*huevos)[i].activo) {
            (*huevos)[i].activo = true;
            (*huevos)[i].es_azul = es_azul;
            (*huevos)[i].gallina_lo_esquiva = esquivable;
            (*huevos)[i].pos = origen;
            (*huevos)[i].vel = vel_inicial;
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

    (*huevos)[*count].activo = true;
    (*huevos)[*count].es_azul = es_azul;
    (*huevos)[*count].gallina_lo_esquiva = esquivable;
    (*huevos)[*count].pos = origen;
    (*huevos)[*count].vel = vel_inicial;
    (*huevos)[*count].vida = 5.0f;
    (*count)++;
}

static void AplicarVelocidadRondaManos(ManoObstaculo manos[MAX_MANOS_OBSTACULO], float mult_vel) {
    for (int m = 0; m < MAX_MANOS_OBSTACULO; m++) {
        manos[m].velocidad = manos[m].velocidad_base * mult_vel;
    }
}

static void InicializarManosObstaculo(ManoObstaculo manos[MAX_MANOS_OBSTACULO], float pj_x, float pj_base_y, float min_z, float max_z, float mult_vel) {
    float margen = 0.8f;
    float z_min = fminf(min_z, max_z) + margen;
    float z_max = fmaxf(min_z, max_z) - margen;
    if (z_max <= z_min) {
        z_min = min_z;
        z_max = max_z;
    }

    // Mano 0: ARRIBA (altura de salto, mano izquierda con -1 en el eje de movimiento Z)
    manos[0].activa = true;
    manos[0].es_mano_arriba = true;
    manos[0].espejo_eje_mov = true;
    manos[0].escala_visual = 1.0f;
    manos[0].tam_colision = (Vector3){ 1.2f, 0.7f, 1.2f };
    manos[0].pos = (Vector3){ pj_x, pj_base_y + 1.85f, z_min + 1.0f };
    manos[0].min_eje = z_min;
    manos[0].max_eje = z_max;
    manos[0].velocidad_base = 3.6f;
    manos[0].dir = 1;
    manos[0].rot_z = 180.0f;

    // Mano 1: ABAJO (altura del pollo, se puede saltar con ESPACIO)
    manos[1].activa = true;
    manos[1].es_mano_arriba = false;
    manos[1].espejo_eje_mov = false;
    manos[1].escala_visual = 1.0f;
    manos[1].tam_colision = (Vector3){ 1.2f, 0.8f, 1.2f };
    manos[1].pos = (Vector3){ pj_x, pj_base_y + 0.4f, z_max - 1.0f };
    manos[1].min_eje = z_min;
    manos[1].max_eje = z_max;
    manos[1].velocidad_base = 3.0f;
    manos[1].dir = -1;
    manos[1].rot_z = 0.0f;

    AplicarVelocidadRondaManos(manos, mult_vel);
}

static void PrepararRondaGaviota(
    int ronda_num,
    Vector3 *gaviota_pos,
    float gaviota_base_y,
    float *gaviota_rot_y,
    Vector3 *pj_pos,
    float pj_base_y,
    int *gallina_dir,
    float *vel_gallina,
    float min_z,
    float max_z,
    float *out_tiempo_ronda,
    float *out_tiempo_ronda_max,
    float *out_cadencia_disparo,
    float *out_cooldown_disparo,
    float *out_cartel_timer,
    Huevo *huevos,
    int num_huevos
) {
    ConfigRondaGaviota cfg = ObtenerConfigRondaGaviota(ronda_num);

    float z_centro = (min_z + max_z) * 0.5f;
    gaviota_pos->y = gaviota_base_y;
    gaviota_pos->z = z_centro;
    *gaviota_rot_y = 0.0f;

    pj_pos->x = gaviota_pos->x;
    pj_pos->y = pj_base_y;
    pj_pos->z = (ronda_num % 2 == 1) ? (max_z - 0.8f) : (min_z + 0.8f);
    pj_pos->z = Clamp(pj_pos->z, min_z, max_z);

    *gallina_dir = (pj_pos->z > z_centro) ? -1 : 1;
    *vel_gallina = cfg.vel_gallina;
    *out_tiempo_ronda = cfg.duracion_segundos;
    *out_tiempo_ronda_max = cfg.duracion_segundos;
    *out_cadencia_disparo = cfg.cadencia_disparo;
    *out_cooldown_disparo = 0.0f;
    *out_cartel_timer = 2.0f;

    for (int i = 0; i < num_huevos; i++) {
        huevos[i].activo = false;
    }
}

static void PrepararRondaPollo(
    int ronda_num,
    ManoObstaculo manos[MAX_MANOS_OBSTACULO],
    float pj_x,
    float pj_base_y,
    float min_z,
    float max_z,
    float *out_tiempo_ronda,
    float *out_tiempo_ronda_max,
    float *out_vida_jefe,
    float *out_vida_jefe_max,
    float *out_cadencia_disparo,
    float *out_cooldown_disparo,
    float *out_cartel_timer,
    Huevo *huevos,
    int num_huevos
) {
    ConfigRondaPollo cfg = ObtenerConfigRondaPollo(ronda_num);
    InicializarManosObstaculo(manos, pj_x, pj_base_y, min_z, max_z, cfg.mult_velocidad_manos);

    *out_tiempo_ronda = cfg.duracion_segundos;
    *out_tiempo_ronda_max = cfg.duracion_segundos;
    *out_vida_jefe_max = cfg.vida_jefe;
    *out_vida_jefe = cfg.vida_jefe;
    *out_cadencia_disparo = cfg.cadencia_disparo;
    *out_cooldown_disparo = 0.0f;
    *out_cartel_timer = 2.0f;

    for (int i = 0; i < num_huevos; i++) {
        huevos[i].activo = false;
    }
}

static void ReiniciarEstadoPartida(
    bool personaje_ok,
    GlbMapScene *personaje,
    float area_min_x, float area_max_x, float area_min_z, float area_max_z,
    float pj_base_y,
    Vector3 *pj_pos, float *pj_vel_y, bool *en_suelo, float *pj_rot_y,
    Vector3 *gaviota_pos, float gaviota_base_y, float *gaviota_rot_y,
    int *gallina_dir, float *vel_gallina_obstaculo,
    float vida_max, float *vida_pollo, float *invuln_pollo_timer,
    int *ronda_actual, float *vida_jefe, float *vida_jefe_max,
    float *cadencia_disparo, float *cooldown_disparo,
    float *tiempo_sec1, bool *dialogo_sec1_activo,
    float *timer_anim_gaviota,
    float *tiempo_ronda, float *tiempo_ronda_max, float *cartel_ronda_timer,
    int *paso_dialogo, float *timer_anim_final, bool *gaviota_huyendo, float *timer_huida_gaviota,
    ManoObstaculo manos[MAX_MANOS_OBSTACULO],
    Huevo *huevos, int num_huevos,
    AnimatedFaceModel *modelo, bool modelo_ok, float pesos[16],
    Vector3 mod_ini_pos, float mod_ini_scale, float mod_ini_rx, float mod_ini_ry,
    Vector3 *mod_actual_pos, float *mod_actual_scale, float *mod_actual_rx, float *mod_actual_ry,
    SeccionJuego *seccion,
    SeccionJuego seccion_destino
) {
    *tiempo_sec1 = 0.0f;
    *dialogo_sec1_activo = false;
    *timer_anim_gaviota = 0.0f;
    *ronda_actual = 1;
    ConfigRondaGaviota cfg_g1 = ObtenerConfigRondaGaviota(1);
    ConfigRondaPollo cfg_p1 = ObtenerConfigRondaPollo(1);
    *tiempo_ronda = cfg_g1.duracion_segundos;
    *tiempo_ronda_max = cfg_g1.duracion_segundos;
    *cartel_ronda_timer = 0.0f;
    *paso_dialogo = 0;
    *timer_anim_final = 0.0f;
    *gaviota_huyendo = false;
    *timer_huida_gaviota = 0.0f;

    *vida_pollo = vida_max;
    *vida_jefe_max = cfg_p1.vida_jefe;
    *vida_jefe = cfg_p1.vida_jefe;
    *cadencia_disparo = cfg_g1.cadencia_disparo;
    *invuln_pollo_timer = 0.0f;
    *cooldown_disparo = 0.0f;

    Vector3 pos_ini = personaje_ok ? personaje->position : (Vector3){ 0.0f, 0.0f, 0.0f };
    pos_ini.x = Clamp(pos_ini.x, area_min_x, area_max_x);
    pos_ini.z = Clamp(pos_ini.z, area_min_z, area_max_z);
    *pj_pos = pos_ini;
    *pj_vel_y = 0.0f;
    *en_suelo = true;
    *pj_rot_y = 0.0f;

    float z_centro = (area_min_z + area_max_z) * 0.5f;
    *gaviota_pos = (Vector3){ pj_pos->x, gaviota_base_y, z_centro };
    *gaviota_rot_y = 0.0f;

    *mod_actual_pos = mod_ini_pos;
    *mod_actual_scale = mod_ini_scale;
    *mod_actual_rx = mod_ini_rx;
    *mod_actual_ry = mod_ini_ry;

    InicializarManosObstaculo(manos, pj_pos->x, pj_base_y, area_min_z, area_max_z, cfg_p1.mult_velocidad_manos);
    for (int i = 0; i < num_huevos; i++) huevos[i].activo = false;
    for (int i = 0; i < 16; i++) pesos[i] = 0.0f;
    if (modelo_ok && modelo && modelo->num_shapes > 1) {
        ApplyShapeWeights(modelo, pesos);
    }

    if (seccion_destino == SECCION_ANIM_ENTRADA_GAVIOTA) {
        pj_pos->y = pj_base_y;
        pj_pos->z = Clamp(area_max_z - 0.8f, area_min_z, area_max_z);
        *gallina_dir = -1;
        *pj_rot_y = 0.0f;
        *gaviota_pos = (Vector3){ pj_pos->x, gaviota_base_y + 7.5f, area_max_z + 9.0f };
        *gaviota_rot_y = 0.0f;
    } else if (seccion_destino == SECCION_2_GAVIOTA) {
        PrepararRondaGaviota(
            1,
            gaviota_pos, gaviota_base_y, gaviota_rot_y,
            pj_pos, pj_base_y, gallina_dir, vel_gallina_obstaculo,
            area_min_z, area_max_z,
            tiempo_ronda, tiempo_ronda_max, cadencia_disparo, cooldown_disparo,
            cartel_ronda_timer, huevos, num_huevos
        );
    }

    *seccion = seccion_destino;
}

static bool DibujarBotonUI(Rectangle rect, const char *texto, Color base_col, Color hover_col, Color texto_col) {
    Vector2 mouse = GetMousePosition();
    bool hover = CheckCollisionPointRec(mouse, rect);
    Color col = hover ? hover_col : base_col;

    DrawRectangleRec(rect, col);
    DrawRectangleLinesEx(rect, 2.0f, RAYWHITE);

    int font_size = 20;
    int tw = MeasureText(texto, font_size);
    int tx = (int)(rect.x + (rect.width - tw) * 0.5f);
    int ty = (int)(rect.y + (rect.height - font_size) * 0.5f);
    DrawText(texto, tx, ty, font_size, texto_col);

    return hover && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
}

static void DibujarCuadroDialogo(const char *hablante, const char *linea1, const char *linea2, Color color_borde, float tiempo_anim) {
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();

    int margin_x = 55;
    int box_w = sw - margin_x * 2;
    int box_h = 132;
    int box_x = margin_x;
    int box_y = sh - box_h - 28;

    DrawRectangle(box_x, box_y, box_w, box_h, Fade((Color){ 14, 18, 28, 255 }, 0.90f));
    DrawRectangleLinesEx((Rectangle){ (float)box_x, (float)box_y, (float)box_w, (float)box_h }, 3.0f, color_borde);

    if (hablante && hablante[0] != '\0') {
        int tag_w = MeasureText(hablante, 20) + 28;
        int tag_h = 32;
        int tag_x = box_x + 18;
        int tag_y = box_y - tag_h + 4;
        DrawRectangle(tag_x, tag_y, tag_w, tag_h, color_borde);
        DrawRectangleLines(tag_x, tag_y, tag_w, tag_h, RAYWHITE);
        DrawText(hablante, tag_x + 14, tag_y + 6, 20, BLACK);
    }

    if (linea1 && linea1[0] != '\0') {
        DrawText(linea1, box_x + 24, box_y + 24, 22, RAYWHITE);
    }
    if (linea2 && linea2[0] != '\0') {
        DrawText(linea2, box_x + 24, box_y + 56, 22, RAYWHITE);
    }

    bool parpadeo = ((int)(tiempo_anim * 2.5f) % 2) == 0;
    Color hint_col = parpadeo ? GOLD : LIGHTGRAY;
    const char *hint = "Presiona ESPACIO para continuar >>";
    int hw = MeasureText(hint, 16);
    DrawText(hint, box_x + box_w - hw - 20, box_y + box_h - 26, 16, hint_col);
}

static Color CalcularTintLuzSol(Color base, Vector3 normal_approx, Vector3 dir_hacia_sol) {
    float ndotl = fmaxf(0.0f, Vector3DotProduct(Vector3Normalize(normal_approx), Vector3Normalize(dir_hacia_sol)));
    float luz = 0.55f + 0.45f * ndotl;
    float r = Clamp((base.r / 255.0f) * luz * 1.04f, 0.0f, 1.0f);
    float g = Clamp((base.g / 255.0f) * luz * 1.00f, 0.0f, 1.0f);
    float b = Clamp((base.b / 255.0f) * luz * 0.90f, 0.0f, 1.0f);
    return (Color){
        (unsigned char)(r * 255.0f),
        (unsigned char)(g * 255.0f),
        (unsigned char)(b * 255.0f),
        base.a
    };
}

static void DibujarManoObstaculo(const GlbMapScene *mano_scene, const ManoObstaculo *m, Vector3 dir_hacia_sol) {
    if (!mano_scene || mano_scene->model.meshCount == 0 || !m || !m->activa) return;

    float base_scale = mano_scene->scale * m->escala_visual;
    float sx = base_scale;
    float sy = base_scale;
    // Escala -1 en el eje de movimiento (eje Z)
    float sz = (m->espejo_eje_mov ? -1.0f : 1.0f) * base_scale;

    Matrix mat_scale = MatrixScale(sx, sy, sz);
    Matrix mat_rot_z = MatrixRotateZ(DEG2RAD * m->rot_z);
    Matrix mat_trans = MatrixTranslate(m->pos.x, m->pos.y, m->pos.z);

    Model temp = mano_scene->model;
    temp.transform = MatrixMultiply(MatrixMultiply(mat_scale, mat_rot_z), mat_trans);

    Vector3 normal_mano = { 0.0f, 0.7f, (m->dir > 0) ? 0.7f : -0.7f };
    Color tint_luz = CalcularTintLuzSol(WHITE, normal_mano, dir_hacia_sol);
    DrawModel(temp, (Vector3){ 0.0f, 0.0f, 0.0f }, 1.0f, tint_luz);
}

static void DibujarSombraEnSuelo(Vector3 obj_pos, float radio_x, float radio_z, float y_suelo, Vector3 dir_sol) {
    float dy = fmaxf(0.05f, obj_pos.y - y_suelo);
    float offset_x = -dir_sol.x * dy * 0.65f;
    float offset_z = -dir_sol.z * dy * 0.65f;

    Vector3 centro = { obj_pos.x + offset_x, y_suelo + 0.02f, obj_pos.z + offset_z };
    Color sombra_col = (Color){ 10, 12, 18, 130 };

    rlDisableBackfaceCulling();
    rlPushMatrix();
    rlTranslatef(centro.x, centro.y, centro.z);
    rlScalef(radio_x, 1.0f, radio_z);

    const int segmentos = 20;
    rlBegin(RL_TRIANGLES);
    rlColor4ub(sombra_col.r, sombra_col.g, sombra_col.b, sombra_col.a);
    for (int i = 0; i < segmentos; i++) {
        float a0 = (2.0f * PI * i) / segmentos;
        float a1 = (2.0f * PI * (i + 1)) / segmentos;
        rlVertex3f(0.0f, 0.0f, 0.0f);
        rlVertex3f(cosf(a0), 0.0f, sinf(a0));
        rlVertex3f(cosf(a1), 0.0f, sinf(a1));
    }
    rlEnd();

    rlPopMatrix();
    rlEnableBackfaceCulling();
}

static void DibujarSolYDireccion(Vector3 pos_sol, Vector3 *out_dir_sol, Vector3 *out_dir_hacia_sol) {
    Vector3 hacia_sol = Vector3Normalize(pos_sol);
    Vector3 dir = Vector3Normalize(Vector3Negate(pos_sol));
    if (out_dir_sol) *out_dir_sol = dir;
    if (out_dir_hacia_sol) *out_dir_hacia_sol = hacia_sol;

    DrawSphere(pos_sol, 1.2f, (Color){ 255, 235, 150, 255 });
    DrawSphereWires(pos_sol, 1.38f, 12, 12, GOLD);
}

static BoundingBox ObtenerBoundingBoxMano(const ManoObstaculo *m) {
    return (BoundingBox){
        .min = (Vector3){
            m->pos.x - m->tam_colision.x * 0.5f,
            m->pos.y - m->tam_colision.y * 0.5f,
            m->pos.z - m->tam_colision.z * 0.5f
        },
        .max = (Vector3){
            m->pos.x + m->tam_colision.x * 0.5f,
            m->pos.y + m->tam_colision.y * 0.5f,
            m->pos.z + m->tam_colision.z * 0.5f
        }
    };
}

static BoundingBox ObtenerBoundingBoxPollo(Vector3 pj_pos) {
    Vector3 tam_pj = { 0.7f, 0.9f, 0.7f };
    return (BoundingBox){
        .min = (Vector3){ pj_pos.x - tam_pj.x * 0.5f, pj_pos.y, pj_pos.z - tam_pj.z * 0.5f },
        .max = (Vector3){ pj_pos.x + tam_pj.x * 0.5f, pj_pos.y + tam_pj.y, pj_pos.z + tam_pj.z * 0.5f }
    };
}

static bool ResolverColisionTangiblePollo(Vector3 *pj_pos, float *pj_vel_y, bool *en_suelo, float pj_base_y, const ManoObstaculo *m) {
    if (!m || !m->activa) return false;

    BoundingBox pj_box = ObtenerBoundingBoxPollo(*pj_pos);
    BoundingBox m_box = ObtenerBoundingBoxMano(m);

    if (!CheckCollisionBoxes(pj_box, m_box)) {
        return false;
    }

    float overlap_x = fminf(pj_box.max.x, m_box.max.x) - fmaxf(pj_box.min.x, m_box.min.x);
    float overlap_y = fminf(pj_box.max.y, m_box.max.y) - fmaxf(pj_box.min.y, m_box.min.y);
    float overlap_z = fminf(pj_box.max.z, m_box.max.z) - fmaxf(pj_box.min.z, m_box.min.z);

    if (overlap_y <= overlap_x && overlap_y <= overlap_z) {
        if (pj_pos->y + 0.45f >= m->pos.y) {
            pj_pos->y = m_box.max.y;
            if (*pj_vel_y < 0.0f) *pj_vel_y = 0.0f;
            *en_suelo = true;
        } else {
            pj_pos->y = m_box.min.y - 0.9f;
            if (*pj_vel_y > 0.0f) *pj_vel_y = 0.0f;
        }
    } else if (overlap_z <= overlap_x && overlap_z <= overlap_y) {
        if (pj_pos->z < m->pos.z) {
            pj_pos->z = m_box.min.z - 0.35f;
        } else {
            pj_pos->z = m_box.max.z + 0.35f;
        }
    } else {
        if (pj_pos->x < m->pos.x) {
            pj_pos->x = m_box.min.x - 0.35f;
        } else {
            pj_pos->x = m_box.max.x + 0.35f;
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

static void DibujarBarraVidaJefe(float vida_actual, float vida_max, int ronda_actual) {
    float ratio = (vida_max > 0.0f) ? Clamp(vida_actual / vida_max, 0.0f, 1.0f) : 0.0f;
    int ancho = 360;
    int alto = 24;
    int x = (GetScreenWidth() - ancho) / 2;
    int y = 18;

    DrawRectangle(x, y, ancho, alto, (Color){ 45, 25, 30, 255 });
    DrawRectangle(x + 2, y + 2, (int)((ancho - 4) * ratio), alto - 4, MAROON);
    DrawRectangleLines(x, y, ancho, alto, GOLD);
    DrawText(TextFormat("Ronda %d/%d - Jefe: %.0f / %.0f", ronda_actual, TOTAL_RONDAS, vida_actual, vida_max),
             x + 10, y + 4, 16, RAYWHITE);
}

static void DibujarBarraObjetivoGallina(int ronda_actual, float tiempo_restante, float tiempo_max) {
    float ratio = (tiempo_max > 0.0f) ? Clamp(tiempo_restante / tiempo_max, 0.0f, 1.0f) : 0.0f;
    int ancho = 380;
    int alto = 24;
    int x = (GetScreenWidth() - ancho) / 2;
    int y = 18;

    DrawRectangle(x, y, ancho, alto, (Color){ 25, 40, 58, 255 });
    Color col_bar = (ratio > 0.35f) ? SKYBLUE : ORANGE;
    DrawRectangle(x + 2, y + 2, (int)((ancho - 4) * ratio), alto - 4, col_bar);
    DrawRectangleLines(x, y, ancho, alto, GOLD);
    DrawText(TextFormat("Gaviota R%d/%d - Acierta a la Gallina (%.1fs)", ronda_actual, TOTAL_RONDAS, tiempo_restante),
             x + 10, y + 4, 15, RAYWHITE);
}

int main(void) {
    InitWindow(960, 640, "Juego - Raylib");
    SetTargetFPS(60);

    Vector3 cam_default_pos = { 0.0f, 4.0f, 10.0f };
    Vector3 cam_default_target = { 0.0f, 1.0f, 0.0f };
    float fov_default = 45.0f;
    CamaraPorDefecto(&cam_default_pos, &cam_default_target, &fov_default);

    Vector3 cam_pos = cam_default_pos;
    Vector3 cam_target = cam_default_target;
    float fov = fov_default;
    CargarCamaraGuardada("assets/camara_inicial.txt", &cam_pos, &cam_target, &fov);
    float fov_angular = fminf(fov + 20.0f, 80.0f);

    Camera3D camera = {
        .position   = cam_default_pos,
        .target     = cam_default_target,
        .up         = (Vector3){ 0.0f, 1.0f, 0.0f },
        .fovy       = fov_default,
        .projection = CAMERA_PERSPECTIVE
    };

    GlbMapConfig cfg_mapa = { 0 };
    GlbMapConfig cfg_personaje = { 0 };
    GlbMapScene mapa = { 0 };
    GlbMapScene personaje = { 0 };
    GlbMapScene mano_glb = { 0 };
    GlbMapScene gaviota_glb = { 0 };

    bool cfg_mapa_ok = LoadGlbConfigByKey("assets/mapa_actual.txt", "assets", "MAPA", &cfg_mapa);
    bool mapa_ok = cfg_mapa_ok && LoadGlbMap(&mapa, cfg_mapa.filepath, cfg_mapa.position, cfg_mapa.scale);

    bool cfg_pers_ok = LoadGlbConfigByKey("assets/mapa_actual.txt", "assets", "PERSONAJE", &cfg_personaje);
    bool personaje_ok = cfg_pers_ok && LoadGlbMap(&personaje, cfg_personaje.filepath, cfg_personaje.position, cfg_personaje.scale);

    bool mano_ok = LoadGlbMap(&mano_glb, "assets/mano.glb", (Vector3){ 0.0f, 0.0f, 0.0f }, 1.0f);
    bool gaviota_ok = LoadGlbMap(&gaviota_glb, "assets/gaviota.glb", (Vector3){ 0.0f, 0.0f, 0.0f }, 1.0f);

    float escala_gaviota = 1.0f;
    if (gaviota_ok) {
        BoundingBox bb_gav = GetModelBoundingBox(gaviota_glb.model);
        float gx = bb_gav.max.x - bb_gav.min.x;
        float gy = bb_gav.max.y - bb_gav.min.y;
        float gz = bb_gav.max.z - bb_gav.min.z;
        float max_g = fmaxf(gx, fmaxf(gy, gz));
        if (max_g > 0.001f) {
            escala_gaviota = 1.35f / max_g;
        }
    }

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

    float gaviota_base_y = pj_base_y + 2.75f;
    Vector3 gaviota_pos = { pj_pos.x, gaviota_base_y, (area_min_z + area_max_z) * 0.5f };
    Vector3 gaviota_vic_ini = gaviota_pos;
    float gaviota_rot_y = 0.0f;
    int gallina_dir = 1;
    float vel_gallina_obstaculo = 3.0f;

    float vida_max = 100.0f;
    float vida_pollo = vida_max;
    float invuln_pollo_timer = 0.0f;

    int ronda_actual = 1;
    int fase_derrota = 1; // 1 = Gaviota, 2 = Pollo
    ConfigRondaGaviota cfg_g1 = ObtenerConfigRondaGaviota(1);
    ConfigRondaPollo cfg_p1 = ObtenerConfigRondaPollo(1);
    float vida_jefe_max = cfg_p1.vida_jefe;
    float vida_jefe = cfg_p1.vida_jefe;
    float cadencia_disparo = cfg_g1.cadencia_disparo;
    float cooldown_disparo = 0.0f;

    ManoObstaculo manos[MAX_MANOS_OBSTACULO] = { 0 };
    InicializarManosObstaculo(manos, pj_pos.x, pj_base_y, area_min_z, area_max_z, cfg_p1.mult_velocidad_manos);

    Huevo *huevos = NULL;
    int num_huevos = 0;
    int cap_huevos = 0;

    SeccionJuego seccion = SECCION_MENU;
    SeccionJuego seccion_antes_pausa = SECCION_2_GAVIOTA;
    bool salir_solicitado = false;

    // Tiempos de SECCION_1_ANIMACION (transicion al 4to round / Fase 2):
    // 1) Traslacion + rotacion (2.5s) -> 2) Gesto facial (1.0s) -> 3) Espera 1.5s -> 4) Dialogo "Te atraparé!!!"
    const float duracion_traslacion_rot = 2.5f;
    const float duracion_gesto_facial = 1.0f;
    const float espera_post_gesto = 1.5f;
    const float duracion_total_sec1 = duracion_traslacion_rot + duracion_gesto_facial + espera_post_gesto;
    const float duracion_entrada_gaviota = 3.2f;

    float tiempo_sec1 = 0.0f;
    bool dialogo_sec1_activo = false;
    float timer_anim_gaviota = 0.0f;
    float tiempo_ronda = cfg_g1.duracion_segundos;
    float tiempo_ronda_max = cfg_g1.duracion_segundos;
    float cartel_ronda_timer = 0.0f;
    float ciclo_sol = 0.0f;
    float ciclo_aleteo = 0.0f;
    float angulo_cam_menu = 0.0f;

    // Variables de animacion de victoria y derrota
    int paso_dialogo = 0;
    float timer_anim_final = 0.0f;
    bool gaviota_huyendo = false;
    float timer_huida_gaviota = 0.0f;
    float escala_inflar_gallina = 1.0f;
    float escala_inflar_gaviota = 1.0f;
    float escala_inflar_modelo = 1.0f;

    Vector3 mod_actual_pos = mod_ini_pos;
    float mod_actual_scale = mod_ini_scale;
    float mod_actual_rx = mod_ini_rx;
    float mod_actual_ry = mod_ini_ry;

    while (!WindowShouldClose() && !salir_solicitado) {
        float dt = GetFrameTime();
        SeccionJuego fase_activa = (seccion == SECCION_PAUSA)
            ? seccion_antes_pausa
            : ((seccion == SECCION_PAUSA_ANIMACION) ? SECCION_1_ANIMACION : seccion);

        escala_inflar_gallina = 1.0f;
        escala_inflar_gaviota = 1.0f;
        escala_inflar_modelo = 1.0f;

        if (seccion == SECCION_MENU) {
            CamaraPorDefecto(&cam_default_pos, &cam_default_target, &fov_default);
            angulo_cam_menu += dt * 0.45f;

            Vector3 rel = Vector3Subtract(cam_default_pos, cam_default_target);
            float radio_xz = sqrtf(rel.x * rel.x + rel.z * rel.z);
            if (radio_xz < 0.01f) radio_xz = 10.0f;

            camera.target = cam_default_target;
            camera.position = (Vector3){
                cam_default_target.x + sinf(angulo_cam_menu) * radio_xz,
                cam_default_pos.y,
                cam_default_target.z + cosf(angulo_cam_menu) * radio_xz
            };
            camera.fovy = fov_default;
        } else if (seccion == SECCION_ANIM_ENTRADA_GAVIOTA) {
            float t = Clamp(timer_anim_gaviota / duracion_entrada_gaviota, 0.0f, 1.0f);
            Vector3 cam_cielo_pos = { cam_pos.x, pj_base_y + 1.15f, cam_pos.z };
            Vector3 cam_cielo_target = { gaviota_pos.x, gaviota_pos.y + 0.35f, gaviota_pos.z };

            if (t < 0.62f) {
                camera.position = cam_cielo_pos;
                camera.target = cam_cielo_target;
                camera.fovy = 50.0f;
            } else {
                float tc = Clamp((t - 0.62f) / 0.38f, 0.0f, 1.0f);
                float sc = tc * tc * (3.0f - 2.0f * tc);
                camera.position = Vector3Lerp(cam_cielo_pos, cam_pos, sc);
                camera.target = Vector3Lerp(cam_cielo_target, cam_target, sc);
                camera.fovy = Lerp(50.0f, fov_angular, sc);
            }
        } else if (seccion == SECCION_ANIM_VICTORIA_GAVIOTA) {
            float t_acercar = Clamp(timer_anim_final / 0.9f, 0.0f, 1.0f);
            float s_acercar = t_acercar * t_acercar * (3.0f - 2.0f * t_acercar);
            camera.position = cam_pos;
            camera.target = Vector3Lerp(cam_target, gaviota_pos, s_acercar);
            camera.fovy = Lerp(fov_angular, 45.0f, s_acercar);
        } else if (seccion == SECCION_ANIM_VICTORIA) {
            camera.position = cam_pos;
            if (paso_dialogo < 2) {
                camera.target = Vector3Lerp(cam_target, (Vector3){ pj_pos.x, pj_pos.y + 0.45f, pj_pos.z }, 0.65f);
                camera.fovy = 50.0f;
            } else {
                camera.target = Vector3Lerp(cam_target, mod_actual_pos, 0.75f);
                camera.fovy = 55.0f;
            }
        } else if (seccion == SECCION_ANIM_DERROTA_GAVIOTA) {
            // Voltear la camara hacia arriba mirando a la gaviota con FOV 45
            camera.position = cam_pos;
            camera.target = (Vector3){ gaviota_pos.x, gaviota_pos.y, gaviota_pos.z };
            camera.fovy = 45.0f;
        } else if (seccion == SECCION_ANIM_DERROTA_POLLO) {
            // Zoom hacia el personaje OpenGL
            float zoom_t = Clamp(timer_anim_final * 2.2f, 0.0f, 1.0f);
            camera.position = Vector3Lerp(cam_pos, mod_actual_pos, 0.42f * zoom_t);
            camera.target = Vector3Lerp(cam_target, mod_actual_pos, 0.85f * zoom_t);
            camera.fovy = Lerp(fov, 26.0f, zoom_t);
        } else {
            camera.position = cam_pos;
            camera.target = cam_target;
            camera.fovy = (fase_activa == SECCION_2_GAVIOTA) ? fov_angular : fov;
        }

        // Control de pausa especifica para la animacion del personaje GLUT y pausa general de juego
        if (seccion == SECCION_1_ANIMACION && IsKeyPressed(KEY_P)) {
            seccion = SECCION_PAUSA_ANIMACION;
            fase_activa = SECCION_1_ANIMACION;
        } else if (seccion == SECCION_PAUSA_ANIMACION && IsKeyPressed(KEY_P)) {
            seccion = SECCION_1_ANIMACION;
            fase_activa = SECCION_1_ANIMACION;
        } else if ((seccion == SECCION_2_GAVIOTA || seccion == SECCION_3_POLLO) && IsKeyPressed(KEY_P)) {
            seccion_antes_pausa = seccion;
            seccion = SECCION_PAUSA;
            fase_activa = seccion_antes_pausa;
        } else if (seccion == SECCION_PAUSA && IsKeyPressed(KEY_P)) {
            seccion = seccion_antes_pausa;
            fase_activa = seccion;
        }

        if (seccion != SECCION_PAUSA && seccion != SECCION_PAUSA_ANIMACION) {
            ciclo_sol += dt * 0.25f;
            ciclo_aleteo += dt * 6.5f;
        }

        if (seccion == SECCION_MENU) {
            if (IsKeyPressed(KEY_ENTER)) {
                ReiniciarEstadoPartida(
                    personaje_ok, &personaje,
                    area_min_x, area_max_x, area_min_z, area_max_z,
                    pj_base_y, &pj_pos, &pj_vel_y, &en_suelo, &pj_rot_y,
                    &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                    &gallina_dir, &vel_gallina_obstaculo,
                    vida_max, &vida_pollo, &invuln_pollo_timer,
                    &ronda_actual, &vida_jefe, &vida_jefe_max,
                    &cadencia_disparo, &cooldown_disparo,
                    &tiempo_sec1, &dialogo_sec1_activo,
                    &timer_anim_gaviota,
                    &tiempo_ronda, &tiempo_ronda_max, &cartel_ronda_timer,
                    &paso_dialogo, &timer_anim_final, &gaviota_huyendo, &timer_huida_gaviota,
                    manos, huevos, num_huevos,
                    &modelo, modelo_ok, pesos,
                    mod_ini_pos, mod_ini_scale, mod_ini_rx, mod_ini_ry,
                    &mod_actual_pos, &mod_actual_scale, &mod_actual_rx, &mod_actual_ry,
                    &seccion, SECCION_ANIM_ENTRADA_GAVIOTA
                );
            }
        } else if (seccion == SECCION_ANIM_ENTRADA_GAVIOTA) {
            timer_anim_gaviota += dt;
            float t = Clamp(timer_anim_gaviota / duracion_entrada_gaviota, 0.0f, 1.0f);
            float s = t * t * (3.0f - 2.0f * t);

            Vector3 gav_dest = { pj_pos.x, gaviota_base_y, (area_min_z + area_max_z) * 0.5f };
            Vector3 gav_ini = { gav_dest.x, gaviota_base_y + 7.5f, area_max_z + 9.0f };

            gaviota_pos = Vector3Lerp(gav_ini, gav_dest, s);
            gaviota_pos.y += sinf(ciclo_aleteo) * 0.10f;
            gaviota_rot_y = 0.0f;

            if (timer_anim_gaviota >= duracion_entrada_gaviota || IsKeyPressed(KEY_ENTER)) {
                ronda_actual = 1;
                PrepararRondaGaviota(
                    ronda_actual,
                    &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                    &pj_pos, pj_base_y, &gallina_dir, &vel_gallina_obstaculo,
                    area_min_z, area_max_z,
                    &tiempo_ronda, &tiempo_ronda_max, &cadencia_disparo, &cooldown_disparo,
                    &cartel_ronda_timer, huevos, num_huevos
                );
                seccion = SECCION_2_GAVIOTA;
            }
        } else if (seccion == SECCION_ANIM_VICTORIA_GAVIOTA) {
            timer_anim_final += dt;
            float t_acercar = Clamp(timer_anim_final / 0.9f, 0.0f, 1.0f);
            float s_acercar = t_acercar * t_acercar * (3.0f - 2.0f * t_acercar);

            Vector3 hacia_cam = Vector3Subtract(cam_pos, gaviota_vic_ini);
            float dist_cam = Vector3Length(hacia_cam);
            Vector3 dir_cam = (dist_cam > 0.001f) ? Vector3Scale(hacia_cam, 1.0f / dist_cam) : (Vector3){ 0.0f, 0.0f, 1.0f };
            float avance = fmaxf(0.0f, dist_cam - 3.6f);
            Vector3 gaviota_vic_dest = Vector3Add(gaviota_vic_ini, Vector3Scale(dir_cam, avance));
            gaviota_vic_dest.y = cam_pos.y - 0.35f;

            gaviota_pos = Vector3Lerp(gaviota_vic_ini, gaviota_vic_dest, s_acercar);
            gaviota_pos.y += sinf(ciclo_aleteo) * 0.06f;
            gaviota_rot_y = atan2f(-(cam_pos.x - gaviota_pos.x), -(cam_pos.z - gaviota_pos.z)) * RAD2DEG;
            escala_inflar_gaviota = 1.0f + 0.22f * sinf(timer_anim_final * 24.0f);

            if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER)) {
                // Inicia animacion del personaje GLUT antes del 4to round (Fase 2)
                tiempo_sec1 = 0.0f;
                dialogo_sec1_activo = false;
                mod_actual_pos = mod_ini_pos;
                mod_actual_scale = mod_ini_scale;
                mod_actual_rx = mod_ini_rx;
                mod_actual_ry = mod_ini_ry;
                for (int i = 0; i < 16; i++) pesos[i] = 0.0f;
                if (modelo_ok && extra_shapes > 0) ApplyShapeWeights(&modelo, pesos);

                pj_pos.y = pj_base_y;
                pj_vel_y = 0.0f;
                en_suelo = true;
                for (int i = 0; i < num_huevos; i++) huevos[i].activo = false;

                seccion = SECCION_1_ANIMACION;
            }
        } else if (seccion == SECCION_1_ANIMACION) {
            tiempo_sec1 += dt;

            // 1. Traslacion y rotacion primero
            float t_mov = Clamp(tiempo_sec1 / duracion_traslacion_rot, 0.0f, 1.0f);
            mod_actual_pos = Vector3Lerp(mod_ini_pos, mod_fin_pos, t_mov);
            mod_actual_scale = Lerp(mod_ini_scale, mod_fin_scale, t_mov);
            mod_actual_rx = Lerp(mod_ini_rx, mod_fin_rx, t_mov);
            mod_actual_ry = Lerp(mod_ini_ry, mod_fin_ry, t_mov);

            // 2. Animacion facial comienza DESPUES de terminar traslacion y rotacion
            float t_sk = 0.0f;
            if (tiempo_sec1 >= duracion_traslacion_rot) {
                t_sk = Clamp((tiempo_sec1 - duracion_traslacion_rot) / duracion_gesto_facial, 0.0f, 1.0f);
            }

            if (modelo_ok && extra_shapes > 0) {
                for (int i = 0; i < extra_shapes && i < 16; i++) pesos[i] = 0.0f;
                pesos[0] = t_sk;
                ApplyShapeWeights(&modelo, pesos);
            }

            // 3. Justo despues del 1.5s de espera, activa el dialogo "Te atraparé!!!"
            if (tiempo_sec1 >= duracion_total_sec1) {
                dialogo_sec1_activo = true;
                float t_habla = tiempo_sec1 - duracion_total_sec1;
                escala_inflar_modelo = 1.0f + 0.14f * sinf(t_habla * 22.0f);
            }

            bool avanzar_a_fase2 = (!dialogo_sec1_activo && IsKeyPressed(KEY_ENTER))
                                || (dialogo_sec1_activo && (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER)));

            if (avanzar_a_fase2) {
                dialogo_sec1_activo = false;
                mod_actual_pos = mod_fin_pos;
                mod_actual_scale = mod_fin_scale;
                mod_actual_rx = mod_fin_rx;
                mod_actual_ry = mod_fin_ry;
                if (modelo_ok && extra_shapes > 0) {
                    pesos[0] = 1.0f;
                    ApplyShapeWeights(&modelo, pesos);
                }

                ronda_actual = 1;
                vida_pollo = vida_max;
                invuln_pollo_timer = 0.0f;
                pj_pos.y = pj_base_y;
                pj_vel_y = 0.0f;
                en_suelo = true;
                PrepararRondaPollo(
                    ronda_actual, manos, pj_pos.x, pj_base_y, area_min_z, area_max_z,
                    &tiempo_ronda, &tiempo_ronda_max, &vida_jefe, &vida_jefe_max, &cadencia_disparo,
                    &cooldown_disparo, &cartel_ronda_timer, huevos, num_huevos
                );
                seccion = SECCION_3_POLLO;
            }
        } else if (seccion == SECCION_PAUSA_ANIMACION) {
            if (dialogo_sec1_activo) {
                float t_habla = tiempo_sec1 - duracion_total_sec1;
                escala_inflar_modelo = 1.0f + 0.14f * sinf(t_habla * 22.0f);
            }

            if (IsKeyPressed(KEY_R)) {
                tiempo_sec1 = 0.0f;
                dialogo_sec1_activo = false;
                mod_actual_pos = mod_ini_pos;
                mod_actual_scale = mod_ini_scale;
                mod_actual_rx = mod_ini_rx;
                mod_actual_ry = mod_ini_ry;
                for (int i = 0; i < 16; i++) pesos[i] = 0.0f;
                if (modelo_ok && extra_shapes > 0) ApplyShapeWeights(&modelo, pesos);
                seccion = SECCION_1_ANIMACION;
            } else if (IsKeyPressed(KEY_ENTER)) {
                dialogo_sec1_activo = false;
                mod_actual_pos = mod_fin_pos;
                mod_actual_scale = mod_fin_scale;
                mod_actual_rx = mod_fin_rx;
                mod_actual_ry = mod_fin_ry;
                if (modelo_ok && extra_shapes > 0) {
                    pesos[0] = 1.0f;
                    ApplyShapeWeights(&modelo, pesos);
                }

                ronda_actual = 1;
                vida_pollo = vida_max;
                invuln_pollo_timer = 0.0f;
                pj_pos.y = pj_base_y;
                pj_vel_y = 0.0f;
                en_suelo = true;
                PrepararRondaPollo(
                    ronda_actual, manos, pj_pos.x, pj_base_y, area_min_z, area_max_z,
                    &tiempo_ronda, &tiempo_ronda_max, &vida_jefe, &vida_jefe_max, &cadencia_disparo,
                    &cooldown_disparo, &cartel_ronda_timer, huevos, num_huevos
                );
                seccion = SECCION_3_POLLO;
            } else if (IsKeyPressed(KEY_M)) {
                ReiniciarEstadoPartida(
                    personaje_ok, &personaje,
                    area_min_x, area_max_x, area_min_z, area_max_z,
                    pj_base_y, &pj_pos, &pj_vel_y, &en_suelo, &pj_rot_y,
                    &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                    &gallina_dir, &vel_gallina_obstaculo,
                    vida_max, &vida_pollo, &invuln_pollo_timer,
                    &ronda_actual, &vida_jefe, &vida_jefe_max,
                    &cadencia_disparo, &cooldown_disparo,
                    &tiempo_sec1, &dialogo_sec1_activo,
                    &timer_anim_gaviota,
                    &tiempo_ronda, &tiempo_ronda_max, &cartel_ronda_timer,
                    &paso_dialogo, &timer_anim_final, &gaviota_huyendo, &timer_huida_gaviota,
                    manos, huevos, num_huevos,
                    &modelo, modelo_ok, pesos,
                    mod_ini_pos, mod_ini_scale, mod_ini_rx, mod_ini_ry,
                    &mod_actual_pos, &mod_actual_scale, &mod_actual_rx, &mod_actual_ry,
                    &seccion, SECCION_MENU
                );
            }
        } else if (seccion == SECCION_2_GAVIOTA) {
            if (cartel_ronda_timer > 0.0f) {
                cartel_ronda_timer -= dt;
                if (cartel_ronda_timer < 0.0f) cartel_ronda_timer = 0.0f;
            }
            if (cooldown_disparo > 0.0f) {
                cooldown_disparo -= dt;
                if (cooldown_disparo < 0.0f) cooldown_disparo = 0.0f;
            }

            tiempo_ronda -= dt;
            if (tiempo_ronda <= 0.0f) {
                tiempo_ronda = 0.0f;
                fase_derrota = 1;
                paso_dialogo = 0;
                timer_anim_final = 0.0f;
                gaviota_huyendo = false;
                timer_huida_gaviota = 0.0f;
                for (int i = 0; i < num_huevos; i++) huevos[i].activo = false;
                seccion = SECCION_ANIM_DERROTA_GAVIOTA;
            }

            // Control de la gaviota (mismo eje Z que la gallina, volando alto)
            float vel_gaviota = 5.4f;
            if (IsKeyDown(KEY_D)) {
                gaviota_pos.z -= vel_gaviota * dt;
                gaviota_rot_y = 0.0f;
            }
            if (IsKeyDown(KEY_A)) {
                gaviota_pos.z += vel_gaviota * dt;
                gaviota_rot_y = 180.0f;
            }
            gaviota_pos.x = pj_pos.x;
            gaviota_pos.z = Clamp(gaviota_pos.z, area_min_z, area_max_z);
            gaviota_pos.y = gaviota_base_y + sinf(ciclo_aleteo) * 0.08f;

            // Soltar huevo azul verticalmente con S (95% primeros 5s, 80% intermedios, 50% ultimos 5s)
            if (IsKeyDown(KEY_S) && cooldown_disparo <= 0.0f) {
                int prob_esquive = ObtenerProbabilidadEsquiveGallina(tiempo_ronda, tiempo_ronda_max);
                Vector3 origen_huevo = { gaviota_pos.x, gaviota_pos.y - 0.35f, gaviota_pos.z };
                Vector3 vel_huevo_azul = { 0.0f, -1.5f, 0.0f };
                DispararHuevoSinLimite(&huevos, &num_huevos, &cap_huevos, origen_huevo, vel_huevo_azul, true, prob_esquive);
                cooldown_disparo = cadencia_disparo;
            }

            // Movimiento y evasion de la gallina segun gallina_lo_esquiva
            bool esquivando = false;
            for (int i = 0; i < num_huevos; i++) {
                if (huevos[i].activo && huevos[i].es_azul && huevos[i].gallina_lo_esquiva && huevos[i].pos.y > pj_base_y + 0.25f) {
                    float dz = huevos[i].pos.z - pj_pos.z;
                    if (fabsf(dz) < 1.45f) {
                        if ((dz > 0.0f && gallina_dir > 0) || (dz < 0.0f && gallina_dir < 0) || fabsf(dz) < 0.55f) {
                            int dir_escape = (dz >= 0.0f) ? -1 : 1;
                            if (dir_escape < 0 && pj_pos.z <= area_min_z + 0.6f) dir_escape = 1;
                            if (dir_escape > 0 && pj_pos.z >= area_max_z - 0.6f) dir_escape = -1;
                            gallina_dir = dir_escape;
                            esquivando = true;
                        }
                        break;
                    }
                }
            }

            float vel_actual_gallina = vel_gallina_obstaculo * (esquivando ? 1.25f : 1.0f);
            pj_pos.x = gaviota_pos.x;
            pj_pos.y = pj_base_y;
            pj_pos.z += gallina_dir * vel_actual_gallina * dt;

            if (pj_pos.z >= area_max_z) {
                pj_pos.z = area_max_z;
                gallina_dir = -1;
            } else if (pj_pos.z <= area_min_z) {
                pj_pos.z = area_min_z;
                gallina_dir = 1;
            }
            pj_rot_y = (gallina_dir > 0) ? 180.0f : 0.0f;

            // Fisica e impacto de los huevos azules
            float gravedad = -18.0f;
            float radio_huevo = 0.17f;
            BoundingBox box_gallina = ObtenerBoundingBoxPollo(pj_pos);
            bool acierto_gallina = false;

            for (int i = 0; i < num_huevos; i++) {
                if (huevos[i].activo) {
                    huevos[i].vida -= dt;
                    huevos[i].vel.y += gravedad * dt;
                    huevos[i].pos = Vector3Add(huevos[i].pos, Vector3Scale(huevos[i].vel, dt));

                    if (CheckCollisionBoxSphere(box_gallina, huevos[i].pos, radio_huevo)) {
                        huevos[i].activo = false;
                        acierto_gallina = true;
                        break;
                    }

                    if (huevos[i].pos.y <= pj_base_y || huevos[i].vida <= 0.0f) {
                        huevos[i].activo = false;
                    }
                }
            }

            if (seccion == SECCION_2_GAVIOTA && acierto_gallina) {
                if (ronda_actual < TOTAL_RONDAS) {
                    ronda_actual++;
                    PrepararRondaGaviota(
                        ronda_actual,
                        &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                        &pj_pos, pj_base_y, &gallina_dir, &vel_gallina_obstaculo,
                        area_min_z, area_max_z,
                        &tiempo_ronda, &tiempo_ronda_max, &cadencia_disparo, &cooldown_disparo,
                        &cartel_ronda_timer, huevos, num_huevos
                    );
                } else {
                    // Termina fase 1 (3 rounds) -> gaviota se acerca y dice "Mua ja ja ja ja"
                    gaviota_vic_ini = gaviota_pos;
                    timer_anim_final = 0.0f;
                    for (int i = 0; i < num_huevos; i++) huevos[i].activo = false;
                    seccion = SECCION_ANIM_VICTORIA_GAVIOTA;
                }
            }
        } else if (seccion == SECCION_3_POLLO) {
            if (cartel_ronda_timer > 0.0f) {
                cartel_ronda_timer -= dt;
                if (cartel_ronda_timer < 0.0f) cartel_ronda_timer = 0.0f;
            }
            if (invuln_pollo_timer > 0.0f) {
                invuln_pollo_timer -= dt;
                if (invuln_pollo_timer < 0.0f) invuln_pollo_timer = 0.0f;
            }
            if (cooldown_disparo > 0.0f) {
                cooldown_disparo -= dt;
                if (cooldown_disparo < 0.0f) cooldown_disparo = 0.0f;
            }

            tiempo_ronda -= dt;
            if (tiempo_ronda <= 0.0f) {
                tiempo_ronda = 0.0f;
                fase_derrota = 2;
                paso_dialogo = 0;
                timer_anim_final = 0.0f;
                for (int i = 0; i < num_huevos; i++) huevos[i].activo = false;
                seccion = SECCION_ANIM_DERROTA_POLLO;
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
                float dir_z = (fabsf(pj_rot_y - 180.0f) < 1.0f) ? 1.0f : -1.0f;
                Vector3 origen_huevo = { pj_pos.x, pj_pos.y + 0.5f, pj_pos.z + dir_z * 0.5f };
                Vector3 vel_huevo = { 0.0f, 3.5f, dir_z * 11.0f };
                DispararHuevoSinLimite(&huevos, &num_huevos, &cap_huevos, origen_huevo, vel_huevo, false, 0);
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

            for (int m = 0; m < MAX_MANOS_OBSTACULO; m++) {
                if (!manos[m].activa) continue;
                manos[m].pos.x = pj_pos.x;
                manos[m].pos.z += manos[m].dir * manos[m].velocidad * dt;

                if (manos[m].pos.z >= manos[m].max_eje) {
                    manos[m].pos.z = manos[m].max_eje;
                    manos[m].dir = -1;
                } else if (manos[m].pos.z <= manos[m].min_eje) {
                    manos[m].pos.z = manos[m].min_eje;
                    manos[m].dir = 1;
                }

                // Rotar suavemente sobre el eje Z segun la direccion en la que avanza o regresa
                float rot_objetivo = (manos[m].dir > 0) ? 180.0f : 0.0f;
                float diff = rot_objetivo - manos[m].rot_z;
                while (diff > 180.0f) diff -= 360.0f;
                while (diff < -180.0f) diff += 360.0f;
                manos[m].rot_z += diff * fminf(1.0f, dt * 12.0f);

                if (ResolverColisionTangiblePollo(&pj_pos, &pj_vel_y, &en_suelo, pj_base_y, &manos[m])) {
                    if (invuln_pollo_timer <= 0.0f) {
                        vida_pollo -= 34.0f;
                        invuln_pollo_timer = 0.8f;
                        if (vida_pollo <= 0.0f) {
                            vida_pollo = 0.0f;
                            fase_derrota = 2;
                            paso_dialogo = 0;
                            timer_anim_final = 0.0f;
                            for (int i = 0; i < num_huevos; i++) huevos[i].activo = false;
                            seccion = SECCION_ANIM_DERROTA_POLLO;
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
                    for (int m = 0; m < MAX_MANOS_OBSTACULO; m++) {
                        if (!manos[m].activa) continue;
                        BoundingBox box = ObtenerBoundingBoxMano(&manos[m]);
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

            if (seccion == SECCION_3_POLLO && vida_jefe <= 0.0f) {
                if (ronda_actual < TOTAL_RONDAS) {
                    ronda_actual++;
                    PrepararRondaPollo(
                        ronda_actual, manos, pj_pos.x, pj_base_y, area_min_z, area_max_z,
                        &tiempo_ronda, &tiempo_ronda_max, &vida_jefe, &vida_jefe_max, &cadencia_disparo,
                        &cooldown_disparo, &cartel_ronda_timer, huevos, num_huevos
                    );
                } else {
                    pj_pos.y = pj_base_y;
                    pj_vel_y = 0.0f;
                    en_suelo = true;
                    invuln_pollo_timer = 0.0f;
                    paso_dialogo = 0;
                    timer_anim_final = 0.0f;
                    for (int i = 0; i < num_huevos; i++) huevos[i].activo = false;
                    seccion = SECCION_ANIM_VICTORIA;
                }
            }
        } else if (seccion == SECCION_ANIM_VICTORIA) {
            timer_anim_final += dt;

            if (paso_dialogo < 2) {
                // La gallina se infla y desinfla rapidamente para simular que habla
                escala_inflar_gallina = 1.0f + 0.24f * sinf(timer_anim_final * 24.0f);
                if (modelo_ok && extra_shapes > 0) {
                    for (int i = 0; i < extra_shapes && i < 16; i++) pesos[i] = 0.0f;
                    pesos[0] = 1.0f;
                    ApplyShapeWeights(&modelo, pesos);
                }
            } else {
                // El personaje GLUT intercala rapidamente entre la shapekey 1 y su figura base
                escala_inflar_gallina = 1.0f;
                if (modelo_ok && extra_shapes > 0) {
                    for (int i = 0; i < extra_shapes && i < 16; i++) pesos[i] = 0.0f;
                    pesos[0] = 0.5f + 0.5f * sinf(timer_anim_final * 22.0f);
                    ApplyShapeWeights(&modelo, pesos);
                }
            }

            if (IsKeyPressed(KEY_SPACE)) {
                paso_dialogo++;
                if (paso_dialogo > 2) {
                    seccion = SECCION_VICTORIA;
                }
            }
        } else if (seccion == SECCION_ANIM_DERROTA_GAVIOTA) {
            timer_anim_final += dt;

            if (!gaviota_huyendo) {
                gaviota_pos.y = gaviota_base_y + sinf(ciclo_aleteo) * 0.08f;
                escala_inflar_gaviota = 1.0f + 0.24f * sinf(timer_anim_final * 24.0f);

                if (IsKeyPressed(KEY_SPACE)) {
                    gaviota_huyendo = true;
                    timer_huida_gaviota = 0.0f;
                    gaviota_rot_y = 0.0f;
                }
            } else {
                // La gaviota deja de hablar y se va volando hacia arriba y lejos
                escala_inflar_gaviota = 1.0f;
                timer_huida_gaviota += dt;
                gaviota_pos.y += 4.2f * dt;
                gaviota_pos.z -= 6.5f * dt;

                if (timer_huida_gaviota >= 2.0f || IsKeyPressed(KEY_SPACE)) {
                    seccion = SECCION_DERROTA;
                }
            }
        } else if (seccion == SECCION_ANIM_DERROTA_POLLO) {
            timer_anim_final += dt;
            // Se infla y desinfla mientras alterna rapidamente entre sus expresiones
            escala_inflar_modelo = 1.0f + 0.20f * sinf(timer_anim_final * 24.0f);

            if (modelo_ok && extra_shapes > 0) {
                for (int i = 0; i < extra_shapes && i < 16; i++) pesos[i] = 0.0f;
                int idx_expr = ((int)(timer_anim_final * 8.0f)) % extra_shapes;
                pesos[idx_expr] = 0.65f + 0.35f * sinf(timer_anim_final * 24.0f);
                ApplyShapeWeights(&modelo, pesos);
            }

            if (IsKeyPressed(KEY_SPACE)) {
                seccion = SECCION_DERROTA;
            }
        } else if (seccion == SECCION_PAUSA || seccion == SECCION_VICTORIA || seccion == SECCION_DERROTA) {
            if (seccion != SECCION_PAUSA && IsKeyPressed(KEY_R)) {
                ReiniciarEstadoPartida(
                    personaje_ok, &personaje,
                    area_min_x, area_max_x, area_min_z, area_max_z,
                    pj_base_y, &pj_pos, &pj_vel_y, &en_suelo, &pj_rot_y,
                    &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                    &gallina_dir, &vel_gallina_obstaculo,
                    vida_max, &vida_pollo, &invuln_pollo_timer,
                    &ronda_actual, &vida_jefe, &vida_jefe_max,
                    &cadencia_disparo, &cooldown_disparo,
                    &tiempo_sec1, &dialogo_sec1_activo,
                    &timer_anim_gaviota,
                    &tiempo_ronda, &tiempo_ronda_max, &cartel_ronda_timer,
                    &paso_dialogo, &timer_anim_final, &gaviota_huyendo, &timer_huida_gaviota,
                    manos, huevos, num_huevos,
                    &modelo, modelo_ok, pesos,
                    mod_ini_pos, mod_ini_scale, mod_ini_rx, mod_ini_ry,
                    &mod_actual_pos, &mod_actual_scale, &mod_actual_rx, &mod_actual_ry,
                    &seccion, SECCION_ANIM_ENTRADA_GAVIOTA
                );
            }
            if (IsKeyPressed(KEY_M)) {
                ReiniciarEstadoPartida(
                    personaje_ok, &personaje,
                    area_min_x, area_max_x, area_min_z, area_max_z,
                    pj_base_y, &pj_pos, &pj_vel_y, &en_suelo, &pj_rot_y,
                    &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                    &gallina_dir, &vel_gallina_obstaculo,
                    vida_max, &vida_pollo, &invuln_pollo_timer,
                    &ronda_actual, &vida_jefe, &vida_jefe_max,
                    &cadencia_disparo, &cooldown_disparo,
                    &tiempo_sec1, &dialogo_sec1_activo,
                    &timer_anim_gaviota,
                    &tiempo_ronda, &tiempo_ronda_max, &cartel_ronda_timer,
                    &paso_dialogo, &timer_anim_final, &gaviota_huyendo, &timer_huida_gaviota,
                    manos, huevos, num_huevos,
                    &modelo, modelo_ok, pesos,
                    mod_ini_pos, mod_ini_scale, mod_ini_rx, mod_ini_ry,
                    &mod_actual_pos, &mod_actual_scale, &mod_actual_rx, &mod_actual_ry,
                    &seccion, SECCION_MENU
                );
            }
        }

        Vector3 pos_sol = {
            cosf(ciclo_sol) * 14.0f,
            12.0f + sinf(ciclo_sol) * 2.5f,
            sinf(ciclo_sol) * 10.0f
        };
        Vector3 dir_sol = { 0.0f, -1.0f, 0.0f };
        Vector3 dir_hacia_sol = { 0.0f, 1.0f, 0.0f };

        BeginDrawing();
            ClearBackground((Color){ 75, 110, 145, 255 });

            if (seccion == SECCION_VICTORIA) {
                ClearBackground((Color){ 20, 45, 35, 255 });
                int cx = GetScreenWidth() / 2;
                int cy = GetScreenHeight() / 2;

                const char *titulo = "VICTORIA";
                int ancho = MeasureText(titulo, 54);
                DrawText(titulo, cx - ancho / 2, cy - 125, 54, GOLD);

                const char *sub1 = "Superaste ambas fases con éxito";
                int w_s1 = MeasureText(sub1, 22);
                DrawText(sub1, cx - w_s1 / 2, cy - 60, 22, RAYWHITE);

                Rectangle btn_reiniciar = { cx - 125.0f, cy - 10.0f, 250.0f, 44.0f };
                if (DibujarBotonUI(btn_reiniciar, "Reiniciar (R)", (Color){ 40, 120, 70, 255 }, (Color){ 55, 155, 90, 255 }, RAYWHITE)) {
                    ReiniciarEstadoPartida(
                        personaje_ok, &personaje,
                        area_min_x, area_max_x, area_min_z, area_max_z,
                        pj_base_y, &pj_pos, &pj_vel_y, &en_suelo, &pj_rot_y,
                        &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                        &gallina_dir, &vel_gallina_obstaculo,
                        vida_max, &vida_pollo, &invuln_pollo_timer,
                        &ronda_actual, &vida_jefe, &vida_jefe_max,
                        &cadencia_disparo, &cooldown_disparo,
                        &tiempo_sec1, &dialogo_sec1_activo,
                        &timer_anim_gaviota,
                        &tiempo_ronda, &tiempo_ronda_max, &cartel_ronda_timer,
                        &paso_dialogo, &timer_anim_final, &gaviota_huyendo, &timer_huida_gaviota,
                        manos, huevos, num_huevos,
                        &modelo, modelo_ok, pesos,
                        mod_ini_pos, mod_ini_scale, mod_ini_rx, mod_ini_ry,
                        &mod_actual_pos, &mod_actual_scale, &mod_actual_rx, &mod_actual_ry,
                        &seccion, SECCION_ANIM_ENTRADA_GAVIOTA
                    );
                }

                Rectangle btn_menu = { cx - 125.0f, cy + 44.0f, 250.0f, 44.0f };
                if (DibujarBotonUI(btn_menu, "Regresar al menú (M)", (Color){ 45, 75, 115, 255 }, (Color){ 65, 105, 155, 255 }, RAYWHITE)) {
                    ReiniciarEstadoPartida(
                        personaje_ok, &personaje,
                        area_min_x, area_max_x, area_min_z, area_max_z,
                        pj_base_y, &pj_pos, &pj_vel_y, &en_suelo, &pj_rot_y,
                        &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                        &gallina_dir, &vel_gallina_obstaculo,
                        vida_max, &vida_pollo, &invuln_pollo_timer,
                        &ronda_actual, &vida_jefe, &vida_jefe_max,
                        &cadencia_disparo, &cooldown_disparo,
                        &tiempo_sec1, &dialogo_sec1_activo,
                        &timer_anim_gaviota,
                        &tiempo_ronda, &tiempo_ronda_max, &cartel_ronda_timer,
                        &paso_dialogo, &timer_anim_final, &gaviota_huyendo, &timer_huida_gaviota,
                        manos, huevos, num_huevos,
                        &modelo, modelo_ok, pesos,
                        mod_ini_pos, mod_ini_scale, mod_ini_rx, mod_ini_ry,
                        &mod_actual_pos, &mod_actual_scale, &mod_actual_rx, &mod_actual_ry,
                        &seccion, SECCION_MENU
                    );
                }

                Rectangle btn_salir = { cx - 125.0f, cy + 98.0f, 250.0f, 44.0f };
                if (DibujarBotonUI(btn_salir, "Salir", (Color){ 130, 40, 45, 255 }, (Color){ 165, 55, 60, 255 }, RAYWHITE)) {
                    salir_solicitado = true;
                }
            } else if (seccion == SECCION_DERROTA) {
                ClearBackground((Color){ 55, 20, 25, 255 });
                int cx = GetScreenWidth() / 2;
                int cy = GetScreenHeight() / 2;

                const char *titulo = "DERROTA";
                int ancho = MeasureText(titulo, 54);
                DrawText(titulo, cx - ancho / 2, cy - 125, 54, RED);

                const char *nombre_fase = (fase_derrota == 1) ? "Fase 1 (Gaviota)" : "Fase 2 (Gallina)";
                const char *sub1 = TextFormat("Caíste en %s - Ronda %d de %d", nombre_fase, ronda_actual, TOTAL_RONDAS);
                int w_s1 = MeasureText(sub1, 22);
                DrawText(sub1, cx - w_s1 / 2, cy - 60, 22, RAYWHITE);

                Rectangle btn_reiniciar = { cx - 125.0f, cy - 10.0f, 250.0f, 44.0f };
                if (DibujarBotonUI(btn_reiniciar, "Reintentar (R)", (Color){ 140, 40, 45, 255 }, (Color){ 175, 55, 60, 255 }, RAYWHITE)) {
                    ReiniciarEstadoPartida(
                        personaje_ok, &personaje,
                        area_min_x, area_max_x, area_min_z, area_max_z,
                        pj_base_y, &pj_pos, &pj_vel_y, &en_suelo, &pj_rot_y,
                        &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                        &gallina_dir, &vel_gallina_obstaculo,
                        vida_max, &vida_pollo, &invuln_pollo_timer,
                        &ronda_actual, &vida_jefe, &vida_jefe_max,
                        &cadencia_disparo, &cooldown_disparo,
                        &tiempo_sec1, &dialogo_sec1_activo,
                        &timer_anim_gaviota,
                        &tiempo_ronda, &tiempo_ronda_max, &cartel_ronda_timer,
                        &paso_dialogo, &timer_anim_final, &gaviota_huyendo, &timer_huida_gaviota,
                        manos, huevos, num_huevos,
                        &modelo, modelo_ok, pesos,
                        mod_ini_pos, mod_ini_scale, mod_ini_rx, mod_ini_ry,
                        &mod_actual_pos, &mod_actual_scale, &mod_actual_rx, &mod_actual_ry,
                        &seccion, SECCION_ANIM_ENTRADA_GAVIOTA
                    );
                }

                Rectangle btn_menu = { cx - 125.0f, cy + 44.0f, 250.0f, 44.0f };
                if (DibujarBotonUI(btn_menu, "Regresar al menú (M)", (Color){ 45, 75, 115, 255 }, (Color){ 65, 105, 155, 255 }, RAYWHITE)) {
                    ReiniciarEstadoPartida(
                        personaje_ok, &personaje,
                        area_min_x, area_max_x, area_min_z, area_max_z,
                        pj_base_y, &pj_pos, &pj_vel_y, &en_suelo, &pj_rot_y,
                        &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                        &gallina_dir, &vel_gallina_obstaculo,
                        vida_max, &vida_pollo, &invuln_pollo_timer,
                        &ronda_actual, &vida_jefe, &vida_jefe_max,
                        &cadencia_disparo, &cooldown_disparo,
                        &tiempo_sec1, &dialogo_sec1_activo,
                        &timer_anim_gaviota,
                        &tiempo_ronda, &tiempo_ronda_max, &cartel_ronda_timer,
                        &paso_dialogo, &timer_anim_final, &gaviota_huyendo, &timer_huida_gaviota,
                        manos, huevos, num_huevos,
                        &modelo, modelo_ok, pesos,
                        mod_ini_pos, mod_ini_scale, mod_ini_rx, mod_ini_ry,
                        &mod_actual_pos, &mod_actual_scale, &mod_actual_rx, &mod_actual_ry,
                        &seccion, SECCION_MENU
                    );
                }

                Rectangle btn_salir = { cx - 125.0f, cy + 98.0f, 250.0f, 44.0f };
                if (DibujarBotonUI(btn_salir, "Salir", (Color){ 95, 35, 45, 255 }, (Color){ 130, 48, 60, 255 }, RAYWHITE)) {
                    salir_solicitado = true;
                }
            } else {
                bool mostrar_gaviota = (
                    fase_activa == SECCION_2_GAVIOTA ||
                    seccion == SECCION_ANIM_ENTRADA_GAVIOTA ||
                    seccion == SECCION_ANIM_VICTORIA_GAVIOTA ||
                    seccion == SECCION_ANIM_DERROTA_GAVIOTA
                );
                bool mostrar_manos = (fase_activa == SECCION_3_POLLO);

                BeginMode3D(camera);
                    DibujarSolYDireccion(pos_sol, &dir_sol, &dir_hacia_sol);
                    DrawGrid(20, 1.0f);

                    if (mapa_ok) {
                        DrawGlbMap(&mapa, CalcularTintLuzSol(WHITE, (Vector3){ 0.0f, 1.0f, 0.0f }, dir_hacia_sol));
                    }

                    if (seccion != SECCION_MENU) {
                        if (personaje_ok) {
                            DibujarSombraEnSuelo(pj_pos, 0.55f * escala_inflar_gallina, 0.55f * escala_inflar_gallina, pj_base_y, dir_sol);
                        }

                        if (mostrar_gaviota) {
                            DibujarSombraEnSuelo(gaviota_pos, 0.65f * escala_inflar_gaviota, 0.65f * escala_inflar_gaviota, pj_base_y, dir_sol);
                        }

                        if (mostrar_manos) {
                            for (int m = 0; m < MAX_MANOS_OBSTACULO; m++) {
                                if (manos[m].activa) {
                                    DibujarSombraEnSuelo(manos[m].pos, 0.65f, 0.65f, pj_base_y, dir_sol);
                                }
                            }
                        }

                        for (int i = 0; i < num_huevos; i++) {
                            if (huevos[i].activo) {
                                DibujarSombraEnSuelo(huevos[i].pos, 0.18f, 0.18f, pj_base_y, dir_sol);
                            }
                        }

                        if (modelo_ok) {
                            float s_mod_sombra = mod_actual_scale * escala_inflar_modelo;
                            DibujarSombraEnSuelo(mod_actual_pos, 0.75f * s_mod_sombra, 0.75f * s_mod_sombra, pj_base_y, dir_sol);
                        }

                        // Dibujar gallina (con efecto inflar/desinflar al hablar)
                        if (personaje_ok) {
                            Color base_pj = (fase_activa == SECCION_3_POLLO && invuln_pollo_timer > 0.0f) ? RED : WHITE;
                            Color tint_pj = CalcularTintLuzSol(base_pj, (Vector3){ 0.0f, 0.8f, 0.4f }, dir_hacia_sol);
                            Matrix mat_inflar_pj = MatrixScale(escala_inflar_gallina, 2.0f - escala_inflar_gallina, escala_inflar_gallina);
                            personaje.model.transform = MatrixMultiply(mat_inflar_pj, MatrixRotateY(DEG2RAD * pj_rot_y));
                            DrawModel(personaje.model, pj_pos, personaje.scale, tint_pj);
                            personaje.model.transform = MatrixIdentity();
                        }

                        // Dibujar gaviota volando (con efecto inflar/desinflar al hablar)
                        if (mostrar_gaviota) {
                            if (gaviota_ok) {
                                Color tint_gav = CalcularTintLuzSol(WHITE, (Vector3){ 0.0f, 0.9f, 0.2f }, dir_hacia_sol);
                                Matrix mat_inflar_gav = MatrixScale(escala_inflar_gaviota, 2.0f - escala_inflar_gaviota, escala_inflar_gaviota);
                                gaviota_glb.model.transform = MatrixMultiply(mat_inflar_gav, MatrixRotateY(DEG2RAD * gaviota_rot_y));
                                DrawModel(gaviota_glb.model, gaviota_pos, gaviota_glb.scale * escala_gaviota, tint_gav);
                                gaviota_glb.model.transform = MatrixIdentity();
                            } else {
                                DrawSphere(gaviota_pos, 0.45f * escala_inflar_gaviota, RAYWHITE);
                            }
                        }

                        // Dibujar manos obstaculo en Fase Pollo
                        if (mostrar_manos) {
                            for (int m = 0; m < MAX_MANOS_OBSTACULO; m++) {
                                if (manos[m].activa) {
                                    if (mano_ok) {
                                        DibujarManoObstaculo(&mano_glb, &manos[m], dir_hacia_sol);
                                    } else {
                                        Color col_m = manos[m].es_mano_arriba ? SKYBLUE : ORANGE;
                                        DrawCubeV(manos[m].pos, manos[m].tam_colision, col_m);
                                    }
                                }
                            }
                        }

                        // Dibujar huevos (azules para gaviota, blancos para gallina)
                        for (int i = 0; i < num_huevos; i++) {
                            if (huevos[i].activo) {
                                Color col_huevo = huevos[i].es_azul ? (Color){ 65, 175, 255, 255 } : RAYWHITE;
                                DrawSphere(huevos[i].pos, 0.16f, col_huevo);
                            }
                        }

                        if (modelo_ok) {
                            Color tint_mod = CalcularTintLuzSol(WHITE, (Vector3){ 0.0f, 0.5f, 0.8f }, dir_hacia_sol);
                            modelo.model.transform = MatrixMultiply(
                                MatrixRotateX(DEG2RAD * mod_actual_rx),
                                MatrixRotateY(DEG2RAD * mod_actual_ry)
                            );
                            DrawAnimatedFaceModel(&modelo, mod_actual_pos, mod_actual_scale * escala_inflar_modelo, tint_mod);
                            modelo.model.transform = MatrixIdentity();
                        }
                    }
                EndMode3D();

                if (seccion == SECCION_MENU) {
                    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.30f));
                    int cx = GetScreenWidth() / 2;
                    int cy = GetScreenHeight() / 2;

                    const char *titulo = "JUEGO GRAFICACION";
                    int w_t = MeasureText(titulo, 48);
                    DrawText(titulo, cx - w_t / 2, cy - 125, 48, GOLD);

                    Rectangle btn_iniciar = { cx - 125.0f, cy - 25.0f, 250.0f, 48.0f };
                    if (DibujarBotonUI(btn_iniciar, "Iniciar juego", (Color){ 35, 115, 65, 255 }, (Color){ 50, 150, 85, 255 }, RAYWHITE)) {
                        ReiniciarEstadoPartida(
                            personaje_ok, &personaje,
                            area_min_x, area_max_x, area_min_z, area_max_z,
                            pj_base_y, &pj_pos, &pj_vel_y, &en_suelo, &pj_rot_y,
                            &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                            &gallina_dir, &vel_gallina_obstaculo,
                            vida_max, &vida_pollo, &invuln_pollo_timer,
                            &ronda_actual, &vida_jefe, &vida_jefe_max,
                            &cadencia_disparo, &cooldown_disparo,
                            &tiempo_sec1, &dialogo_sec1_activo,
                            &timer_anim_gaviota,
                            &tiempo_ronda, &tiempo_ronda_max, &cartel_ronda_timer,
                            &paso_dialogo, &timer_anim_final, &gaviota_huyendo, &timer_huida_gaviota,
                            manos, huevos, num_huevos,
                            &modelo, modelo_ok, pesos,
                            mod_ini_pos, mod_ini_scale, mod_ini_rx, mod_ini_ry,
                            &mod_actual_pos, &mod_actual_scale, &mod_actual_rx, &mod_actual_ry,
                            &seccion, SECCION_ANIM_ENTRADA_GAVIOTA
                        );
                    }

                    Rectangle btn_salir = { cx - 125.0f, cy + 37.0f, 250.0f, 48.0f };
                    if (DibujarBotonUI(btn_salir, "Salir", (Color){ 135, 40, 45, 255 }, (Color){ 170, 55, 60, 255 }, RAYWHITE)) {
                        salir_solicitado = true;
                    }
                } else if (seccion == SECCION_ANIM_ENTRADA_GAVIOTA) {
                    DrawText("FASE 1 - ¡LA GAVIOTA LLEGA!", 15, 15, 22, SKYBLUE);
                    DrawText("ENTER para saltar", 15, 44, 16, YELLOW);
                } else if (seccion == SECCION_ANIM_VICTORIA_GAVIOTA) {
                    DibujarCuadroDialogo(
                        "GAVIOTA",
                        "Mua ja ja ja ja",
                        "",
                        SKYBLUE,
                        timer_anim_final
                    );
                } else if (seccion == SECCION_1_ANIMACION || seccion == SECCION_PAUSA_ANIMACION) {
                    if (!dialogo_sec1_activo) {
                        const char *etapa_txt = "Traslación y rotación";
                        if (tiempo_sec1 >= duracion_traslacion_rot + duracion_gesto_facial) {
                            etapa_txt = "Preparando diálogo...";
                        } else if (tiempo_sec1 >= duracion_traslacion_rot) {
                            etapa_txt = "Gesto facial";
                        }
                        DrawText(TextFormat("TRANSICIÓN FASE 2 (4to Round): %s (%.1f / %.1f s)", etapa_txt, tiempo_sec1, duracion_total_sec1),
                                 15, 15, 20, SKYBLUE);
                        DrawText("P: Pausar animación | ENTER: Saltar a Fase 2", 15, 42, 16, YELLOW);
                    } else {
                        DrawText("P: Pausar | ESPACIO: Continuar a Fase 2", 15, 15, 16, YELLOW);
                        if (seccion == SECCION_1_ANIMACION) {
                            DibujarCuadroDialogo(
                                "PERSONAJE GLUT",
                                "Te atraparé!!!",
                                "",
                                RED,
                                tiempo_sec1 - duracion_total_sec1
                            );
                        }
                    }

                    Rectangle btn_pausa_anim = { GetScreenWidth() - 125, 15, 110, 34 };
                    const char *txt_btn_anim = (seccion == SECCION_PAUSA_ANIMACION) ? "Reanudar" : "Pausa (P)";
                    if (DibujarBotonUI(btn_pausa_anim, txt_btn_anim, (Color){ 45, 60, 85, 255 }, (Color){ 70, 95, 130, 255 }, RAYWHITE)) {
                        seccion = (seccion == SECCION_PAUSA_ANIMACION) ? SECCION_1_ANIMACION : SECCION_PAUSA_ANIMACION;
                    }

                    if (seccion == SECCION_PAUSA_ANIMACION) {
                        int cx = GetScreenWidth() / 2;
                        int cy = GetScreenHeight() / 2;

                        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.58f));
                        const char *p_titulo = "ANIMACIÓN EN PAUSA";
                        int w_p = MeasureText(p_titulo, 44);
                        DrawText(p_titulo, cx - w_p / 2, cy - 155, 44, GOLD);

                        Rectangle btn_reanudar = { cx - 140.0f, cy - 85.0f, 280.0f, 44.0f };
                        if (DibujarBotonUI(btn_reanudar, "Reanudar animación (P)", (Color){ 40, 110, 75, 255 }, (Color){ 55, 145, 95, 255 }, RAYWHITE)) {
                            seccion = SECCION_1_ANIMACION;
                        }

                        Rectangle btn_reiniciar_anim = { cx - 140.0f, cy - 31.0f, 280.0f, 44.0f };
                        if (DibujarBotonUI(btn_reiniciar_anim, "Reiniciar animación (R)", (Color){ 50, 95, 135, 255 }, (Color){ 70, 125, 175, 255 }, RAYWHITE)) {
                            tiempo_sec1 = 0.0f;
                            dialogo_sec1_activo = false;
                            mod_actual_pos = mod_ini_pos;
                            mod_actual_scale = mod_ini_scale;
                            mod_actual_rx = mod_ini_rx;
                            mod_actual_ry = mod_ini_ry;
                            for (int i = 0; i < 16; i++) pesos[i] = 0.0f;
                            if (modelo_ok && extra_shapes > 0) ApplyShapeWeights(&modelo, pesos);
                            seccion = SECCION_1_ANIMACION;
                        }

                        Rectangle btn_saltar = { cx - 140.0f, cy + 23.0f, 280.0f, 44.0f };
                        if (DibujarBotonUI(btn_saltar, "Saltar a Fase 2 (ENTER)", (Color){ 135, 95, 35, 255 }, (Color){ 170, 125, 50, 255 }, RAYWHITE)) {
                            dialogo_sec1_activo = false;
                            mod_actual_pos = mod_fin_pos;
                            mod_actual_scale = mod_fin_scale;
                            mod_actual_rx = mod_fin_rx;
                            mod_actual_ry = mod_fin_ry;
                            if (modelo_ok && extra_shapes > 0) {
                                pesos[0] = 1.0f;
                                ApplyShapeWeights(&modelo, pesos);
                            }

                            ronda_actual = 1;
                            vida_pollo = vida_max;
                            invuln_pollo_timer = 0.0f;
                            pj_pos.y = pj_base_y;
                            pj_vel_y = 0.0f;
                            en_suelo = true;
                            PrepararRondaPollo(
                                ronda_actual, manos, pj_pos.x, pj_base_y, area_min_z, area_max_z,
                                &tiempo_ronda, &tiempo_ronda_max, &vida_jefe, &vida_jefe_max, &cadencia_disparo,
                                &cooldown_disparo, &cartel_ronda_timer, huevos, num_huevos
                            );
                            seccion = SECCION_3_POLLO;
                        }

                        Rectangle btn_menu = { cx - 140.0f, cy + 77.0f, 280.0f, 44.0f };
                        if (DibujarBotonUI(btn_menu, "Regresar al menú (M)", (Color){ 45, 75, 115, 255 }, (Color){ 65, 105, 155, 255 }, RAYWHITE)) {
                            ReiniciarEstadoPartida(
                                personaje_ok, &personaje,
                                area_min_x, area_max_x, area_min_z, area_max_z,
                                pj_base_y, &pj_pos, &pj_vel_y, &en_suelo, &pj_rot_y,
                                &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                                &gallina_dir, &vel_gallina_obstaculo,
                                vida_max, &vida_pollo, &invuln_pollo_timer,
                                &ronda_actual, &vida_jefe, &vida_jefe_max,
                                &cadencia_disparo, &cooldown_disparo,
                                &tiempo_sec1, &dialogo_sec1_activo,
                                &timer_anim_gaviota,
                                &tiempo_ronda, &tiempo_ronda_max, &cartel_ronda_timer,
                                &paso_dialogo, &timer_anim_final, &gaviota_huyendo, &timer_huida_gaviota,
                                manos, huevos, num_huevos,
                                &modelo, modelo_ok, pesos,
                                mod_ini_pos, mod_ini_scale, mod_ini_rx, mod_ini_ry,
                                &mod_actual_pos, &mod_actual_scale, &mod_actual_rx, &mod_actual_ry,
                                &seccion, SECCION_MENU
                            );
                        }

                        Rectangle btn_salir = { cx - 140.0f, cy + 131.0f, 280.0f, 44.0f };
                        if (DibujarBotonUI(btn_salir, "Salir", (Color){ 130, 40, 45, 255 }, (Color){ 165, 55, 60, 255 }, RAYWHITE)) {
                            salir_solicitado = true;
                        }
                    }
                } else if (seccion == SECCION_ANIM_VICTORIA) {
                    if (paso_dialogo == 0) {
                        DibujarCuadroDialogo(
                            "GALLINA",
                            "¡Vaya que es difícil ser una gallina!",
                            "",
                            GOLD,
                            timer_anim_final
                        );
                    } else if (paso_dialogo == 1) {
                        DibujarCuadroDialogo(
                            "GALLINA",
                            "Primero una gaviota me persigue, ahora me querían convertir en nuggets.",
                            "",
                            GOLD,
                            timer_anim_final
                        );
                    } else {
                        DibujarCuadroDialogo(
                            "PERSONAJE GLUT",
                            "Yo solo te quiero dar medicina, tienes moco de pavo... y eres gallina.",
                            "",
                            SKYBLUE,
                            timer_anim_final
                        );
                    }
                } else if (seccion == SECCION_ANIM_DERROTA_GAVIOTA) {
                    if (!gaviota_huyendo) {
                        DibujarCuadroDialogo(
                            "GAVIOTA",
                            "Nadie cayó en mis bromitas hoy, je, je.",
                            "",
                            SKYBLUE,
                            timer_anim_final
                        );
                    }
                } else if (seccion == SECCION_ANIM_DERROTA_POLLO) {
                    DibujarCuadroDialogo(
                        "PERSONAJE OPENGL",
                        "¡YO QUERÍA MIS NUGGETS!",
                        "",
                        RED,
                        timer_anim_final
                    );
                } else if (seccion == SECCION_2_GAVIOTA || seccion == SECCION_3_POLLO || seccion == SECCION_PAUSA) {
                    if (fase_activa == SECCION_2_GAVIOTA) {
                        DibujarBarraObjetivoGallina(ronda_actual, tiempo_ronda, tiempo_ronda_max);
                        Color col_t = (tiempo_ronda <= 5.0f) ? RED : SKYBLUE;
                        DrawText(TextFormat("FASE 1 (GAVIOTA) R%d/%d | Tiempo: %.1f s", ronda_actual, TOTAL_RONDAS, tiempo_ronda),
                                 15, 15, 20, col_t);
                        DrawText("D: Adelante | A: Atrás | S: Soltar huevo azul | P: Pausa",
                                 15, 44, 16, YELLOW);
                    } else {
                        DibujarBarraVidaJefe(vida_jefe, vida_jefe_max, ronda_actual);
                        DrawText(TextFormat("FASE 2 (GALLINA) R%d/%d | Tiempo: %.1f s", ronda_actual, TOTAL_RONDAS, tiempo_ronda),
                                 15, 15, 20, GREEN);
                        DrawText("D: Adelante | A: Atrás | ESPACIO: Saltar | S: Disparar | P: Pausa",
                                 15, 44, 16, YELLOW);
                        DibujarBarraVidaPollo(vida_pollo, vida_max);
                    }

                    Rectangle btn_pausa = { GetScreenWidth() - 125, 15, 110, 34 };
                    const char *txt_btn = (seccion == SECCION_PAUSA) ? "Reanudar" : "Pausa (P)";
                    if (DibujarBotonUI(btn_pausa, txt_btn, (Color){ 45, 60, 85, 255 }, (Color){ 70, 95, 130, 255 }, RAYWHITE)) {
                        if (seccion == SECCION_PAUSA) {
                            seccion = seccion_antes_pausa;
                        } else {
                            seccion_antes_pausa = seccion;
                            seccion = SECCION_PAUSA;
                        }
                    }

                    if ((seccion == SECCION_2_GAVIOTA || seccion == SECCION_3_POLLO) && cartel_ronda_timer > 0.0f) {
                        const char *round_txt = TextFormat("RONDA %d", ronda_actual);
                        int w_txt = MeasureText(round_txt, 56);
                        int x_txt = (GetScreenWidth() - w_txt) / 2;
                        int y_txt = GetScreenHeight() / 2 - 40;
                        DrawRectangle(x_txt - 24, y_txt - 12, w_txt + 48, 80, Fade(BLACK, 0.65f));
                        DrawText(round_txt, x_txt, y_txt, 56, GOLD);
                    }

                    if (seccion == SECCION_PAUSA) {
                        int cx = GetScreenWidth() / 2;
                        int cy = GetScreenHeight() / 2;

                        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.55f));
                        const char *p_titulo = "JUEGO EN PAUSA";
                        int w_p = MeasureText(p_titulo, 46);
                        DrawText(p_titulo, cx - w_p / 2, cy - 115, 46, RAYWHITE);

                        Rectangle btn_reanudar = { cx - 125.0f, cy - 45.0f, 250.0f, 44.0f };
                        if (DibujarBotonUI(btn_reanudar, "Reanudar (P)", (Color){ 40, 110, 75, 255 }, (Color){ 55, 145, 95, 255 }, RAYWHITE)) {
                            seccion = seccion_antes_pausa;
                        }

                        Rectangle btn_menu = { cx - 125.0f, cy + 9.0f, 250.0f, 44.0f };
                        if (DibujarBotonUI(btn_menu, "Regresar al menú (M)", (Color){ 45, 75, 115, 255 }, (Color){ 65, 105, 155, 255 }, RAYWHITE)) {
                            ReiniciarEstadoPartida(
                                personaje_ok, &personaje,
                                area_min_x, area_max_x, area_min_z, area_max_z,
                                pj_base_y, &pj_pos, &pj_vel_y, &en_suelo, &pj_rot_y,
                                &gaviota_pos, gaviota_base_y, &gaviota_rot_y,
                                &gallina_dir, &vel_gallina_obstaculo,
                                vida_max, &vida_pollo, &invuln_pollo_timer,
                                &ronda_actual, &vida_jefe, &vida_jefe_max,
                                &cadencia_disparo, &cooldown_disparo,
                                &tiempo_sec1, &dialogo_sec1_activo,
                                &timer_anim_gaviota,
                                &tiempo_ronda, &tiempo_ronda_max, &cartel_ronda_timer,
                                &paso_dialogo, &timer_anim_final, &gaviota_huyendo, &timer_huida_gaviota,
                                manos, huevos, num_huevos,
                                &modelo, modelo_ok, pesos,
                                mod_ini_pos, mod_ini_scale, mod_ini_rx, mod_ini_ry,
                                &mod_actual_pos, &mod_actual_scale, &mod_actual_rx, &mod_actual_ry,
                                &seccion, SECCION_MENU
                            );
                        }

                        Rectangle btn_salir = { cx - 125.0f, cy + 63.0f, 250.0f, 44.0f };
                        if (DibujarBotonUI(btn_salir, "Salir", (Color){ 130, 40, 45, 255 }, (Color){ 165, 55, 60, 255 }, RAYWHITE)) {
                            salir_solicitado = true;
                        }
                    }
                }
            }
        EndDrawing();
    }

    free(huevos);
    if (gaviota_ok) UnloadGlbMap(&gaviota_glb);
    if (mano_ok) UnloadGlbMap(&mano_glb);
    if (modelo_ok) UnloadAnimatedFaceModel(&modelo);
    if (personaje_ok) UnloadGlbMap(&personaje);
    if (mapa_ok) UnloadGlbMap(&mapa);
    CloseWindow();
    return 0;
}
