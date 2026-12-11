#ifndef FISICA_COMBATE_H
#define FISICA_COMBATE_H

#include <stdbool.h>
#include "raylib.h"
#include "ConfigJuego.h"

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
    bool es_mano_arriba;
    bool espejo_eje_mov;
    Vector3 pos;
    Vector3 tam_colision;
    float escala_visual;
    float rot_z;
    float min_eje;
    float max_eje;
    float velocidad_base;
    float velocidad;
    int dir;
} ManoObstaculo;

void DispararHuevoSinLimite(Huevo **huevos, int *count, int *cap, Vector3 origen, Vector3 vel_inicial, bool es_azul, int prob_esquive_pct);
void AplicarVelocidadRondaManos(ManoObstaculo manos[MAX_MANOS_OBSTACULO], float mult_vel);
void InicializarManosObstaculo(ManoObstaculo manos[MAX_MANOS_OBSTACULO], float pj_x, float pj_base_y, float min_z, float max_z, float mult_vel);
BoundingBox ObtenerBoundingBoxMano(const ManoObstaculo *m);
BoundingBox ObtenerBoundingBoxPollo(Vector3 pj_pos);
bool ResolverColisionTangiblePollo(Vector3 *pj_pos, float *pj_vel_y, bool *en_suelo, float pj_base_y, const ManoObstaculo *m);

#endif // FISICA_COMBATE_H
