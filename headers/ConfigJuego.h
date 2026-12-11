#ifndef CONFIG_JUEGO_H
#define CONFIG_JUEGO_H

#include <stdbool.h>
#include "raylib.h"
#include "ConstruirModelo.h"

#define MAX_MANOS_OBSTACULO 2
#define TOTAL_RONDAS 3

#define SHAPE_FELIZ   0
#define SHAPE_ENOJADO 1
#define SHAPE_ERIZADO 2
#define SHAPE_LISO    3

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

void EstablecerExpresion(AnimatedFaceModel *modelo, bool modelo_ok, int extra_shapes, float pesos[16], int indice_shape, float peso);
ConfigRondaGaviota ObtenerConfigRondaGaviota(int ronda);
ConfigRondaPollo ObtenerConfigRondaPollo(int ronda);
int ObtenerProbabilidadEsquiveGallina(float tiempo_restante, float duracion_total);

void CamaraPorDefecto(Vector3 *out_pos, Vector3 *out_target, float *out_fov);
bool CargarCamaraGuardada(const char *path, Vector3 *out_pos, Vector3 *out_target, float *out_fov);
bool CargarUbicacionModelo(const char *path, Vector3 *out_pos, float *out_scale, float *out_rot_x, float *out_rot_y);
bool CargarAreaGuardada(const char *path, float *min_x, float *max_x, float *min_z, float *max_z);

#endif // CONFIG_JUEGO_H
