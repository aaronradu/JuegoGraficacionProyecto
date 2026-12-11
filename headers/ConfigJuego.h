#ifndef CONFIG_JUEGO_H
#define CONFIG_JUEGO_H

#include <stdbool.h>
#include <stddef.h>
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

// ---------------------------------------------------------------------------
// Archivo de configuracion UNICO (assets/config.txt)
// Cada linea:  CLAVE valores...     (# = comentario, lineas vacias se ignoran)
//
//   MAPA            archivo.glb  X Y Z ESCALA
//   PERSONAJE       archivo.glb  X Y Z ESCALA
//   CAMARA          POS_X POS_Y POS_Z TARGET_X TARGET_Y TARGET_Z FOV
//   MODELO_INICIAL  X Y Z ESCALA ROT_X ROT_Y
//   MODELO_FINAL    X Y Z ESCALA ROT_X ROT_Y
//   AREA            MIN_X MAX_X MIN_Z MAX_Z
// ---------------------------------------------------------------------------
#define CONFIG_JUEGO_PATH     "assets/config.txt"
#define CFG_CLAVE_CAMARA      "CAMARA"
#define CFG_CLAVE_MODELO_INI  "MODELO_INICIAL"
#define CFG_CLAVE_MODELO_FIN  "MODELO_FINAL"
#define CFG_CLAVE_AREA        "AREA"

// Primitivas genericas: buscar una clave / reescribir solo su linea (conserva comentarios y el resto)
bool ConfigBuscarLinea(const char *path, const char *clave, char *out_args, size_t out_size);
bool ConfigGuardarLinea(const char *path, const char *clave, const char *args);

void CamaraPorDefecto(Vector3 *out_pos, Vector3 *out_target, float *out_fov);

bool CargarCamaraGuardada(const char *path, Vector3 *out_pos, Vector3 *out_target, float *out_fov);
bool CargarUbicacionModelo(const char *path, const char *clave, Vector3 *out_pos, float *out_scale, float *out_rot_x, float *out_rot_y);
bool CargarAreaGuardada(const char *path, float *min_x, float *max_x, float *min_z, float *max_z);

bool GuardarCamaraInicial(const char *path, Vector3 pos, Vector3 target, float fov);
bool GuardarUbicacionModelo(const char *path, const char *clave, Vector3 pos, float scale, float rot_x, float rot_y);
bool GuardarAreaJuego(const char *path, float min_x, float max_x, float min_z, float max_z);

#endif // CONFIG_JUEGO_H
