#include "FisicaCombate.h"
#include <math.h>
#include <stdlib.h>

void DispararHuevoSinLimite(Huevo **huevos, int *count, int *cap, Vector3 origen, Vector3 vel_inicial, bool es_azul, int prob_esquive_pct) {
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

void AplicarVelocidadRondaManos(ManoObstaculo manos[MAX_MANOS_OBSTACULO], float mult_vel) {
    for (int m = 0; m < MAX_MANOS_OBSTACULO; m++) {
        manos[m].velocidad = manos[m].velocidad_base * mult_vel;
    }
}

void InicializarManosObstaculo(ManoObstaculo manos[MAX_MANOS_OBSTACULO], float pj_x, float pj_base_y, float min_z, float max_z, float mult_vel) {
    float margen = 0.8f;
    float z_min = fminf(min_z, max_z) + margen;
    float z_max = fmaxf(min_z, max_z) - margen;
    if (z_max <= z_min) {
        z_min = min_z;
        z_max = max_z;
    }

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

BoundingBox ObtenerBoundingBoxMano(const ManoObstaculo *m) {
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

BoundingBox ObtenerBoundingBoxPollo(Vector3 pj_pos) {
    Vector3 tam_pj = { 0.7f, 0.9f, 0.7f };
    return (BoundingBox){
        .min = (Vector3){ pj_pos.x - tam_pj.x * 0.5f, pj_pos.y, pj_pos.z - tam_pj.z * 0.5f },
        .max = (Vector3){ pj_pos.x + tam_pj.x * 0.5f, pj_pos.y + tam_pj.y, pj_pos.z + tam_pj.z * 0.5f }
    };
}

bool ResolverColisionTangiblePollo(Vector3 *pj_pos, float *pj_vel_y, bool *en_suelo, float pj_base_y, const ManoObstaculo *m) {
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
