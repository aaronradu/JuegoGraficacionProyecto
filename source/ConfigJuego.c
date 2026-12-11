#include "ConfigJuego.h"
#include <math.h>
#include <stdio.h>
#include "raymath.h"

void EstablecerExpresion(AnimatedFaceModel *modelo, bool modelo_ok, int extra_shapes, float pesos[16], int indice_shape, float peso) {
    for (int i = 0; i < 16; i++) pesos[i] = 0.0f;
    if (modelo_ok && modelo && extra_shapes > 0 && indice_shape >= 0 && indice_shape < extra_shapes && indice_shape < 16) {
        pesos[indice_shape] = Clamp(peso, 0.0f, 1.0f);
    }
    if (modelo_ok && modelo && extra_shapes > 0) {
        ApplyShapeWeights(modelo, pesos);
    }
}

ConfigRondaGaviota ObtenerConfigRondaGaviota(int ronda) {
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
        return (ConfigRondaGaviota){
            .numero = 3,
            .vel_gallina = 6.4f,
            .cadencia_disparo = 0.45f,
            .duracion_segundos = 15.0f
        };
    }
}

ConfigRondaPollo ObtenerConfigRondaPollo(int ronda) {
    if (ronda <= 1) {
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

int ObtenerProbabilidadEsquiveGallina(float tiempo_restante, float duracion_total) {
    float tiempo_transcurrido = duracion_total - tiempo_restante;
    if (tiempo_transcurrido <= 5.0f) {
        return 95;
    } else if (tiempo_restante <= 5.0f) {
        return 50;
    } else {
        return 80;
    }
}

void CamaraPorDefecto(Vector3 *out_pos, Vector3 *out_target, float *out_fov) {
    *out_pos = (Vector3){ 0.0f, 4.0f, 10.0f };
    *out_target = (Vector3){ 0.0f, 1.0f, 0.0f };
    *out_fov = 45.0f;
}

bool CargarCamaraGuardada(const char *path, Vector3 *out_pos, Vector3 *out_target, float *out_fov) {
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

bool CargarUbicacionModelo(const char *path, Vector3 *out_pos, float *out_scale, float *out_rot_x, float *out_rot_y) {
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

bool CargarAreaGuardada(const char *path, float *min_x, float *max_x, float *min_z, float *max_z) {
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
